/**
 * @file fat32_ro.c
 * @brief Minimal FAT32/FAT16 root-directory reader and in-place rename helper.
 */

#include "fat32_ro.h"
#include "sdio_sd.h"

/** @brief 32-bit aligned single-sector scratch buffer for FAT/dir parsing. */
static uint8_t g_sec_buf[SD_BLOCK_SIZE] __attribute__((aligned(4)));

static uint16_t rd_le16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8U);
}

static uint32_t rd_le32(const uint8_t *p)
{
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8U) |
           ((uint32_t)p[2] << 16U) |
           ((uint32_t)p[3] << 24U);
}

static uint32_t cluster_to_lba(const FatVolume_t *vol, uint32_t cluster)
{
    return vol->data_lba + (cluster - 2UL) * vol->sectors_per_cluster;
}

static bool fat_is_eoc(const FatVolume_t *vol, uint32_t cluster)
{
    if (vol->is_fat32 != 0U) {
        return (cluster >= 0x0FFFFFF8UL) || (cluster < 2UL);
    }
    return (cluster >= 0xFFF8UL) || (cluster < 2UL);
}

static uint32_t fat_next_cluster(const FatVolume_t *vol, uint32_t cluster)
{
    uint32_t fat_offset = (vol->is_fat32 != 0U) ? (cluster * 4UL) : (cluster * 2UL);
    uint32_t fat_sec = vol->fat_lba + (fat_offset / SD_BLOCK_SIZE);
    uint32_t ent_off = fat_offset % SD_BLOCK_SIZE;

    if (!sd_read_blocks(fat_sec, 1UL, g_sec_buf)) {
        return 0x0FFFFFFFUL;
    }
    if (vol->is_fat32 != 0U) {
        return rd_le32(&g_sec_buf[ent_off]) & 0x0FFFFFFFUL;
    }
    return (uint32_t)rd_le16(&g_sec_buf[ent_off]);
}

bool fat_mount(FatVolume_t *vol)
{
    if (!sd_read_blocks(0UL, 1UL, g_sec_buf)) {
        return false;
    }
    if ((g_sec_buf[510] != 0x55U) || (g_sec_buf[511] != 0xAAU)) {
        return false;
    }

    uint32_t part_lba = 0UL;
    /* Detect MBR partition table vs direct VBR (superfloppy). */
    if (!((g_sec_buf[54] == 'F' && g_sec_buf[55] == 'A' && g_sec_buf[56] == 'T') ||
          (g_sec_buf[82] == 'F' && g_sec_buf[83] == 'A' && g_sec_buf[84] == 'T'))) {
        part_lba = rd_le32(&g_sec_buf[446 + 8]);
        if ((part_lba == 0UL) || !sd_read_blocks(part_lba, 1UL, g_sec_buf)) {
            return false;
        }
        if ((g_sec_buf[510] != 0x55U) || (g_sec_buf[511] != 0xAAU)) {
            return false;
        }
    }

    uint16_t bytes_per_sec = rd_le16(&g_sec_buf[11]);
    uint8_t  sec_per_clus  = g_sec_buf[13];
    uint16_t rsvd_secs     = rd_le16(&g_sec_buf[14]);
    uint8_t  num_fats      = g_sec_buf[16];
    uint16_t root_ent_cnt  = rd_le16(&g_sec_buf[17]);
    uint32_t tot_sec       = rd_le16(&g_sec_buf[19]);
    uint32_t fat_sz        = rd_le16(&g_sec_buf[22]);

    if (tot_sec == 0UL) tot_sec = rd_le32(&g_sec_buf[32]);
    if (fat_sz == 0UL)  fat_sz  = rd_le32(&g_sec_buf[36]);

    if ((bytes_per_sec != SD_BLOCK_SIZE) || (sec_per_clus == 0U) ||
        (num_fats == 0U) || (fat_sz == 0UL)) {
        return false;
    }

    uint32_t root_dir_secs = ((uint32_t)root_ent_cnt * 32UL + (SD_BLOCK_SIZE - 1UL)) / SD_BLOCK_SIZE;
    uint32_t first_data_sec = (uint32_t)rsvd_secs + ((uint32_t)num_fats * fat_sz) + root_dir_secs;
    uint32_t data_secs = tot_sec - first_data_sec;
    uint32_t count_of_clusters = data_secs / (uint32_t)sec_per_clus;

    if (count_of_clusters < 4085UL) {
        return false; /* Reject FAT12 */
    }

    vol->is_fat32            = (count_of_clusters >= 65525UL) ? 1U : 0U;
    vol->part_lba            = part_lba;
    vol->fat_lba             = part_lba + (uint32_t)rsvd_secs;
    vol->root_dir_lba        = vol->fat_lba + ((uint32_t)num_fats * fat_sz);
    vol->root_dir_sectors    = root_dir_secs;
    vol->data_lba            = part_lba + first_data_sec;
    vol->root_cluster        = (vol->is_fat32 != 0U) ? rd_le32(&g_sec_buf[44]) : 0UL;
    vol->sectors_per_cluster = (uint32_t)sec_per_clus;
    vol->total_clusters      = count_of_clusters;
    return true;
}

static bool match_dir_sector(const FatVolume_t *vol, uint32_t lba,
                             const char name11[11], FatFile_t *file_out, bool *end_of_dir)
{
    if (!sd_read_blocks(lba, 1UL, g_sec_buf)) {
        *end_of_dir = true;
        return false;
    }
    for (uint16_t off = 0U; off < SD_BLOCK_SIZE; off += 32U) {
        const uint8_t *ent = &g_sec_buf[off];
        if (ent[0] == 0x00U) {
            *end_of_dir = true;
            return false;
        }
        if ((ent[0] == 0xE5U) || ((ent[11] & 0x18U) != 0U)) {
            continue; /* Deleted, volume label, LFN, or subdirectory */
        }
        bool same = true;
        for (uint8_t k = 0U; k < 11U; k++) {
            if ((char)ent[k] != name11[k]) {
                same = false;
                break;
            }
        }
        if (same) {
            uint32_t clus_hi = (uint32_t)rd_le16(&ent[20]);
            uint32_t clus_lo = (uint32_t)rd_le16(&ent[26]);
            file_out->vol              = vol;
            file_out->first_cluster    = (vol->is_fat32 != 0U) ? ((clus_hi << 16U) | clus_lo) : clus_lo;
            file_out->cur_cluster      = file_out->first_cluster;
            file_out->cur_offset       = 0UL;
            file_out->file_size        = rd_le32(&ent[28]);
            file_out->dir_entry_lba    = lba;
            file_out->dir_entry_offset = off;
            return true;
        }
    }
    return false;
}

bool fat_open_root_file(const FatVolume_t *vol, const char name11[11], FatFile_t *file_out)
{
    bool end_of_dir = false;
    if (vol->is_fat32 != 0U) {
        uint32_t clus = vol->root_cluster;
        while (!fat_is_eoc(vol, clus)) {
            uint32_t base_lba = cluster_to_lba(vol, clus);
            for (uint32_t s = 0UL; s < vol->sectors_per_cluster; s++) {
                if (match_dir_sector(vol, base_lba + s, name11, file_out, &end_of_dir)) {
                    return true;
                }
                if (end_of_dir) return false;
            }
            clus = fat_next_cluster(vol, clus);
        }
        return false;
    }

    for (uint32_t s = 0UL; s < vol->root_dir_sectors; s++) {
        if (match_dir_sector(vol, vol->root_dir_lba + s, name11, file_out, &end_of_dir)) {
            return true;
        }
        if (end_of_dir) return false;
    }
    return false;
}

bool fat_seek(FatFile_t *f, uint32_t offset)
{
    if (offset > f->file_size) {
        return false;
    }
    uint32_t clus_bytes = f->vol->sectors_per_cluster * SD_BLOCK_SIZE;
    uint32_t clus_hops  = offset / clus_bytes;
    uint32_t clus       = f->first_cluster;

    for (uint32_t i = 0UL; i < clus_hops; i++) {
        if (fat_is_eoc(f->vol, clus)) {
            return false;
        }
        clus = fat_next_cluster(f->vol, clus);
    }
    f->cur_cluster = clus;
    f->cur_offset  = offset;
    return true;
}

bool fat_read(FatFile_t *f, uint8_t *dst, uint32_t len, uint32_t *br_out)
{
    uint32_t remaining_file = (f->cur_offset < f->file_size) ? (f->file_size - f->cur_offset) : 0UL;
    if (len > remaining_file) {
        len = remaining_file;
    }

    uint32_t total_read = 0UL;
    uint32_t clus_bytes = f->vol->sectors_per_cluster * SD_BLOCK_SIZE;

    while (len > 0UL) {
        if (fat_is_eoc(f->vol, f->cur_cluster)) {
            return false;
        }
        uint32_t off_in_clus = f->cur_offset % clus_bytes;
        uint32_t sec_in_clus = off_in_clus / SD_BLOCK_SIZE;
        uint32_t off_in_sec  = off_in_clus % SD_BLOCK_SIZE;
        uint32_t lba         = cluster_to_lba(f->vol, f->cur_cluster) + sec_in_clus;

        /* Fast path: aligned multi-sector DMA directly into dst when within cluster. */
        if ((off_in_sec == 0UL) && (len >= SD_BLOCK_SIZE) && (((uint32_t)dst & 3UL) == 0UL)) {
            uint32_t secs_left_in_clus = f->vol->sectors_per_cluster - sec_in_clus;
            uint32_t secs_req = len / SD_BLOCK_SIZE;
            uint32_t secs_now = (secs_req < secs_left_in_clus) ? secs_req : secs_left_in_clus;
            if (!sd_read_blocks(lba, secs_now, dst)) {
                return false;
            }
            uint32_t bytes_now = secs_now * SD_BLOCK_SIZE;
            dst += bytes_now;
            f->cur_offset += bytes_now;
            total_read += bytes_now;
            len -= bytes_now;
        } else {
            if (!sd_read_blocks(lba, 1UL, g_sec_buf)) {
                return false;
            }
            uint32_t avail = SD_BLOCK_SIZE - off_in_sec;
            uint32_t chunk = (len < avail) ? len : avail;
            for (uint32_t k = 0UL; k < chunk; k++) {
                dst[k] = g_sec_buf[off_in_sec + k];
            }
            dst += chunk;
            f->cur_offset += chunk;
            total_read += chunk;
            len -= chunk;
        }

        if (((f->cur_offset % clus_bytes) == 0UL) && (f->cur_offset < f->file_size)) {
            f->cur_cluster = fat_next_cluster(f->vol, f->cur_cluster);
        }
    }

    if (br_out != 0) {
        *br_out = total_read;
    }
    return true;
}

bool fat_rename_root_file(FatFile_t *f, const char new_name11[11])
{
    if (!sd_read_blocks(f->dir_entry_lba, 1UL, g_sec_buf)) {
        return false;
    }
    /* Mark any immediately preceding VFAT LFN entries (attr == 0x0F) deleted (0xE5)
     * so host OSes do not see stale/mismatched "firmware.upd" LFN checksums. */
    uint16_t off = f->dir_entry_offset;
    while (off >= 32U) {
        off = (uint16_t)(off - 32U);
        if (g_sec_buf[off + 11U] == 0x0FU) {
            g_sec_buf[off] = 0xE5U;
        } else {
            break;
        }
    }
    for (uint8_t k = 0U; k < 11U; k++) {
        g_sec_buf[f->dir_entry_offset + k] = (uint8_t)new_name11[k];
    }
    return sd_write_block(f->dir_entry_lba, g_sec_buf);
}

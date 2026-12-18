/**
 * @file fat32_ro.h
 * @brief Minimal FAT32 / FAT16 reader for root-directory FIRMWARE.UPD ingestion.
 */

#ifndef FAT32_RO_H
#define FAT32_RO_H

#include <stdbool.h>
#include <stdint.h>

/** @brief Mounted FAT volume metadata. */
typedef struct {
    uint8_t  is_fat32;           /**< 1 = FAT32, 0 = FAT16 */
    uint32_t part_lba;           /**< Partition start LBA (0 if superfloppy) */
    uint32_t fat_lba;            /**< First FAT table start LBA */
    uint32_t data_lba;           /**< Cluster 2 start LBA */
    uint32_t root_dir_lba;       /**< FAT16 fixed root directory LBA */
    uint32_t root_dir_sectors;   /**< FAT16 root directory sector count */
    uint32_t root_cluster;       /**< FAT32 root directory first cluster */
    uint32_t sectors_per_cluster;/**< Sectors per cluster (power of 2) */
    uint32_t total_clusters;     /**< Total data clusters on volume */
} FatVolume_t;

/** @brief Open file descriptor for streaming a root-directory 8.3 file. */
typedef struct {
    const FatVolume_t *vol;      /**< Parent mounted volume */
    uint32_t first_cluster;      /**< Starting cluster of file */
    uint32_t cur_cluster;        /**< Current cluster during sequential read */
    uint32_t cur_offset;         /**< Current byte offset from start of file */
    uint32_t file_size;          /**< File size in bytes */
    uint32_t dir_entry_lba;      /**< Sector containing this file's 32-byte dir entry */
    uint16_t dir_entry_offset;   /**< Byte offset (0..480) of dir entry within sector */
} FatFile_t;

/**
 * @brief Mount the primary FAT32 or FAT16 partition on the initialized SD card.
 * @param vol Volume structure to populate.
 * @return true if a valid FAT32/FAT16 filesystem was mounted.
 */
bool fat_mount(FatVolume_t *vol);

/**
 * @brief Open an 8.3 filename in the root directory (e.g., "FIRMWAREUPD").
 * @param vol        Mounted volume.
 * @param name11     11-character space-padded uppercase 8.3 name ("FIRMWAREUPD").
 * @param file_out   File handle populated on success.
 * @return true if the file was located.
 */
bool fat_open_root_file(const FatVolume_t *vol, const char name11[11], FatFile_t *file_out);

/**
 * @brief Seek to a byte offset within an open file.
 * @param f      Open file handle.
 * @param offset Target byte offset (0 .. file_size).
 * @return true on success.
 */
bool fat_seek(FatFile_t *f, uint32_t offset);

/**
 * @brief Read bytes sequentially from an open file.
 * @param f       Open file handle.
 * @param dst     Destination buffer.
 * @param len     Number of bytes requested.
 * @param br_out  Actual bytes read (may be NULL).
 * @return true on success, false on SD read or FAT chain error.
 */
bool fat_read(FatFile_t *f, uint8_t *dst, uint32_t len, uint32_t *br_out);

/**
 * @brief Rename an open root-directory file in place (e.g., to "FIRMWAREBAK").
 * @param f          Open file handle.
 * @param new_name11 11-character space-padded uppercase 8.3 name.
 * @return true if directory sector write succeeded.
 */
bool fat_rename_root_file(FatFile_t *f, const char new_name11[11]);

#endif /* FAT32_RO_H */

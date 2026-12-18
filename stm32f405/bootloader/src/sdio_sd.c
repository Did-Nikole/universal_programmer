/**
 * @file sdio_sd.c
 * @brief Bare-metal 4-bit SDIO + DMA2 Stream 3 driver with PG15 Card Detect.
 */

#include "sdio_sd.h"
#include "board_v33.h"
#include "clock.h"

#define SD_CMD_TIMEOUT_MS   200UL
#define SD_DATA_TIMEOUT_MS  1000UL

static uint16_t g_card_rca = 0U;
static bool     g_card_sdhc = false;

void sd_cd_init(void)
{
    RCC->AHB1ENR |= SD_CD_RCC_AHB1ENR;
    (void)RCC->AHB1ENR;

    /* PB15: Input with internal pull-up (LOW = card seated). */
    SD_CD_PORT->MODER &= ~(3UL << (SD_CD_PIN_NUM * 2U));
    SD_CD_PORT->PUPDR = (SD_CD_PORT->PUPDR & ~(3UL << (SD_CD_PIN_NUM * 2U))) |
                        (1UL << (SD_CD_PIN_NUM * 2U));
}

void sd_cd_deinit(void)
{
    SD_CD_PORT->MODER &= ~(3UL << (SD_CD_PIN_NUM * 2U));
    SD_CD_PORT->PUPDR &= ~(3UL << (SD_CD_PIN_NUM * 2U));
}

bool sd_is_card_inserted(void)
{
    return ((SD_CD_PORT->IDR & SD_CD_MASK) == 0UL);
}

static bool sd_send_cmd(uint8_t cmd_idx, uint32_t arg, uint32_t wait_resp, bool check_crc)
{
    SDIO->ICR = SDIO_ICR_STATIC_FLAGS;
    SDIO->ARG = arg;
    SDIO->CMD = (uint32_t)(cmd_idx & 0x3FU) | wait_resp | SDIO_CMD_CPSMEN;

    uint32_t start = systick_get_ms();
    if (wait_resp == 0UL) {
        while ((SDIO->STA & SDIO_STA_CMDSENT) == 0UL) {
            if ((uint32_t)(systick_get_ms() - start) >= SD_CMD_TIMEOUT_MS) {
                return false;
            }
        }
        SDIO->ICR = SDIO_ICR_STATIC_FLAGS;
        return true;
    }

    while (1) {
        uint32_t sta = SDIO->STA;
        if ((sta & SDIO_STA_CTIMEOUT) != 0UL) {
            SDIO->ICR = SDIO_ICR_STATIC_FLAGS;
            return false;
        }
        if ((sta & SDIO_STA_CCRCFAIL) != 0UL) {
            SDIO->ICR = SDIO_ICR_STATIC_FLAGS;
            return !check_crc;
        }
        if ((sta & SDIO_STA_CMDREND) != 0UL) {
            SDIO->ICR = SDIO_ICR_STATIC_FLAGS;
            return true;
        }
        if ((uint32_t)(systick_get_ms() - start) >= SD_CMD_TIMEOUT_MS) {
            return false;
        }
    }
}

static bool sd_wait_transfer_state(void)
{
    uint32_t start = systick_get_ms();
    while ((uint32_t)(systick_get_ms() - start) < SD_DATA_TIMEOUT_MS) {
        if (sd_send_cmd(13U, (uint32_t)g_card_rca << 16U, SDIO_CMD_WAITRESP_SHORT, true)) {
            uint32_t state = (SDIO->RESP1 >> 9U) & 0x0FUL;
            if (state == 4UL) { /* TRAN state */
                return true;
            }
        }
        systick_delay_ms(1UL);
    }
    return false;
}

bool sd_init(void)
{
    g_card_rca  = 0U;
    g_card_sdhc = false;

    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN | RCC_AHB1ENR_GPIODEN | RCC_AHB1ENR_DMA2EN;
    RCC->APB2ENR |= RCC_APB2ENR_SDIOEN;
    (void)RCC->APB2ENR;

    /* PC8..PC12: SDIO_D0..D3, SDIO_CK (AF12, Push-Pull, Pull-Up, Very High speed). */
    for (uint32_t pin = 8U; pin <= 12U; pin++) {
        GPIOC->MODER   = (GPIOC->MODER & ~(3UL << (pin * 2U))) | (2UL << (pin * 2U));
        GPIOC->OTYPER &= ~(1UL << pin);
        GPIOC->OSPEEDR = (GPIOC->OSPEEDR & ~(3UL << (pin * 2U))) | (3UL << (pin * 2U));
        GPIOC->PUPDR   = (GPIOC->PUPDR & ~(3UL << (pin * 2U))) | (1UL << (pin * 2U));
        GPIOC->AFR[1]  = (GPIOC->AFR[1] & ~(0xFUL << ((pin - 8U) * 4U))) |
                         ((uint32_t)SDIO_AF << ((pin - 8U) * 4U));
    }

    /* PD2: SDIO_CMD (AF12, Push-Pull, Pull-Up, Very High speed). */
    GPIOD->MODER   = (GPIOD->MODER & ~(3UL << (2U * 2U))) | (2UL << (2U * 2U));
    GPIOD->OTYPER &= ~(1UL << 2U);
    GPIOD->OSPEEDR = (GPIOD->OSPEEDR & ~(3UL << (2U * 2U))) | (3UL << (2U * 2U));
    GPIOD->PUPDR   = (GPIOD->PUPDR & ~(3UL << (2U * 2U))) | (1UL << (2U * 2U));
    GPIOD->AFR[0]  = (GPIOD->AFR[0] & ~(0xFUL << (2U * 4U))) |
                     ((uint32_t)SDIO_AF << (2U * 4U));

    /* Reset SDIO peripheral. */
    RCC->APB2RSTR |= RCC_APB2RSTR_SDIORST;
    RCC->APB2RSTR &= ~RCC_APB2RSTR_SDIORST;

    /* Power on and start 1-bit clock <= 400 kHz: 48 MHz / (118 + 2) = 400 kHz. */
    SDIO->POWER = SDIO_POWER_PWRCTRL_ON;
    SDIO->CLKCR = 118UL | SDIO_CLKCR_CLKEN;
    systick_delay_ms(2UL);

    /* CMD0: GO_IDLE_STATE */
    if (!sd_send_cmd(0U, 0UL, 0UL, false)) return false;

    /* CMD8: SEND_IF_COND (2.7-3.6V, check pattern 0xAA) */
    bool v2_card = false;
    if (sd_send_cmd(8U, 0x000001AAUL, SDIO_CMD_WAITRESP_SHORT, true)) {
        if ((SDIO->RESP1 & 0xFFUL) == 0xAAUL) {
            v2_card = true;
        }
    }

    /* ACMD41: SD_SEND_OP_COND until card ready (bit 31 set). */
    uint32_t start = systick_get_ms();
    uint32_t ocr = 0UL;
    while (1) {
        if (!sd_send_cmd(55U, 0UL, SDIO_CMD_WAITRESP_SHORT, true)) return false;
        uint32_t acmd41_arg = 0x80100000UL | (v2_card ? 0x40000000UL : 0UL);
        if (!sd_send_cmd(41U, acmd41_arg, SDIO_CMD_WAITRESP_SHORT, false)) return false;
        ocr = SDIO->RESP1;
        if ((ocr & 0x80000000UL) != 0UL) {
            break;
        }
        if ((uint32_t)(systick_get_ms() - start) >= 1000UL) {
            return false;
        }
        systick_delay_ms(5UL);
    }
    g_card_sdhc = ((ocr & 0x40000000UL) != 0UL);

    /* CMD2: ALL_SEND_CID (R2 long response, no CRC7 check) */
    if (!sd_send_cmd(2U, 0UL, SDIO_CMD_WAITRESP_LONG, false)) return false;

    /* CMD3: SEND_RELATIVE_ADDR */
    if (!sd_send_cmd(3U, 0UL, SDIO_CMD_WAITRESP_SHORT, true)) return false;
    g_card_rca = (uint16_t)(SDIO->RESP1 >> 16U);

    /* CMD7: SELECT_CARD */
    if (!sd_send_cmd(7U, (uint32_t)g_card_rca << 16U, SDIO_CMD_WAITRESP_SHORT, true)) {
        return false;
    }

    /* CMD16: SET_BLOCKLEN = 512 bytes (required for SDSC, harmless on SDHC) */
    if (!g_card_sdhc) {
        if (!sd_send_cmd(16U, SD_BLOCK_SIZE, SDIO_CMD_WAITRESP_SHORT, true)) {
            return false;
        }
    }

    /* Switch to 4-bit wide bus via ACMD6 (arg = 2). */
    if (!sd_send_cmd(55U, (uint32_t)g_card_rca << 16U, SDIO_CMD_WAITRESP_SHORT, true)) {
        return false;
    }
    if (!sd_send_cmd(6U, 2UL, SDIO_CMD_WAITRESP_SHORT, true)) {
        return false;
    }

    /* Ramp SDIO_CK to 24 MHz (48 MHz / (0 + 2)) in 4-bit mode. */
    SDIO->CLKCR = 0UL | SDIO_CLKCR_CLKEN | SDIO_CLKCR_WIDBUS_4B;
    return true;
}

void sd_deinit(void)
{
    DMA2_Stream3->CR &= ~DMA_SxCR_EN;
    while ((DMA2_Stream3->CR & DMA_SxCR_EN) != 0UL) {
        __asm__ volatile("nop");
    }
    DMA2->LIFCR = DMA_LIFCR_STREAM3_ALL;

    SDIO->DCTRL = 0UL;
    SDIO->CLKCR = 0UL;
    SDIO->POWER = 0UL;

    RCC->APB2RSTR |= RCC_APB2RSTR_SDIORST;
    RCC->APB2RSTR &= ~RCC_APB2RSTR_SDIORST;
    RCC->APB2ENR  &= ~RCC_APB2ENR_SDIOEN;
    RCC->AHB1ENR  &= ~RCC_AHB1ENR_DMA2EN;

    for (uint32_t pin = 8U; pin <= 12U; pin++) {
        GPIOC->MODER &= ~(3UL << (pin * 2U));
        GPIOC->PUPDR &= ~(3UL << (pin * 2U));
    }
    GPIOD->MODER &= ~(3UL << (2U * 2U));
    GPIOD->PUPDR &= ~(3UL << (2U * 2U));
}

bool sd_read_blocks(uint32_t lba, uint32_t count, uint8_t *buf)
{
    if ((count == 0UL) || (buf == 0) || (((uint32_t)buf & 3UL) != 0UL)) {
        return false;
    }
    if (!sd_wait_transfer_state()) {
        return false;
    }

    uint32_t total_bytes = count * SD_BLOCK_SIZE;
    uint32_t addr = g_card_sdhc ? lba : (lba * SD_BLOCK_SIZE);

    /* Configure DMA2 Stream 3 Channel 4 (SDIO RX, Peripheral Flow Controller). */
    DMA2_Stream3->CR &= ~DMA_SxCR_EN;
    while ((DMA2_Stream3->CR & DMA_SxCR_EN) != 0UL) {
        __asm__ volatile("nop");
    }
    DMA2->LIFCR = DMA_LIFCR_STREAM3_ALL;
    DMA2_Stream3->PAR  = (uint32_t)&SDIO->FIFO;
    DMA2_Stream3->M0AR = (uint32_t)buf;
    DMA2_Stream3->NDTR = total_bytes / 4UL;
    DMA2_Stream3->FCR  = DMA_SxFCR_DMDIS | DMA_SxFCR_FTH_FULL;
    DMA2_Stream3->CR   = DMA_SxCR_CHSEL_4 | DMA_SxCR_MBURST_INCR4 | DMA_SxCR_PBURST_INCR4 |
                         DMA_SxCR_PL_VHIGH | DMA_SxCR_MSIZE_WORD | DMA_SxCR_PSIZE_WORD |
                         DMA_SxCR_MINC | DMA_SxCR_DIR_P2M | DMA_SxCR_PFCTRL;
    DMA2_Stream3->CR |= DMA_SxCR_EN;

    /* Prepare SDIO DPSM for DMA read before issuing CMD17/CMD18. */
    SDIO->DCTRL  = 0UL;
    SDIO->ICR    = SDIO_ICR_STATIC_FLAGS;
    SDIO->DTIMER = 0xFFFFFFFFUL;
    SDIO->DLEN   = total_bytes;
    SDIO->DCTRL  = SDIO_DCTRL_DBLOCKSIZE_512 | SDIO_DCTRL_DMAEN |
                   SDIO_DCTRL_DTDIR_READ | SDIO_DCTRL_DTEN;

    uint8_t cmd = (count > 1UL) ? 18U : 17U;
    if (!sd_send_cmd(cmd, addr, SDIO_CMD_WAITRESP_SHORT, true)) {
        DMA2_Stream3->CR &= ~DMA_SxCR_EN;
        SDIO->DCTRL = 0UL;
        return false;
    }

    uint32_t start = systick_get_ms();
    bool ok = false;
    while ((uint32_t)(systick_get_ms() - start) < SD_DATA_TIMEOUT_MS) {
        uint32_t sta = SDIO->STA;
        if ((sta & (SDIO_STA_DCRCFAIL | SDIO_STA_DTIMEOUT |
                    SDIO_STA_RXOVERR | SDIO_STA_STBITERR)) != 0UL) {
            break;
        }
        if (((sta & SDIO_STA_DATAEND) != 0UL) && ((DMA2->LISR & DMA_LISR_TCIF3) != 0UL)) {
            ok = true;
            break;
        }
    }

    if (count > 1UL) {
        (void)sd_send_cmd(12U, 0UL, SDIO_CMD_WAITRESP_SHORT, true);
    }

    DMA2_Stream3->CR &= ~DMA_SxCR_EN;
    SDIO->DCTRL = 0UL;
    SDIO->ICR   = SDIO_ICR_STATIC_FLAGS;
    return ok;
}

bool sd_write_block(uint32_t lba, const uint8_t *buf)
{
    if ((buf == 0) || (((uint32_t)buf & 3UL) != 0UL)) {
        return false;
    }
    if (!sd_wait_transfer_state()) {
        return false;
    }

    uint32_t addr = g_card_sdhc ? lba : (lba * SD_BLOCK_SIZE);

    SDIO->DCTRL  = 0UL;
    SDIO->ICR    = SDIO_ICR_STATIC_FLAGS;
    SDIO->DTIMER = 0xFFFFFFFFUL;
    SDIO->DLEN   = SD_BLOCK_SIZE;

    if (!sd_send_cmd(24U, addr, SDIO_CMD_WAITRESP_SHORT, true)) {
        return false;
    }

    SDIO->DCTRL = SDIO_DCTRL_DBLOCKSIZE_512 | SDIO_DCTRL_DTEN;

    const uint32_t *words = (const uint32_t *)buf;
    uint32_t written = 0UL;
    uint32_t start = systick_get_ms();
    bool ok = false;

    while ((uint32_t)(systick_get_ms() - start) < SD_DATA_TIMEOUT_MS) {
        uint32_t sta = SDIO->STA;
        if ((sta & (SDIO_STA_DCRCFAIL | SDIO_STA_DTIMEOUT |
                    SDIO_STA_TXUNDERR | SDIO_STA_STBITERR)) != 0UL) {
            break;
        }
        if ((written < 128UL) && ((sta & SDIO_STA_TXFIFOHE) != 0UL)) {
            for (uint32_t k = 0UL; (k < 8UL) && (written < 128UL); k++) {
                SDIO->FIFO = words[written++];
            }
        }
        if ((sta & SDIO_STA_DATAEND) != 0UL) {
            ok = true;
            break;
        }
    }

    SDIO->DCTRL = 0UL;
    SDIO->ICR   = SDIO_ICR_STATIC_FLAGS;
    if (!ok) {
        return false;
    }
    return sd_wait_transfer_state();
}

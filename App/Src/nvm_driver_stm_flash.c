/******************************************************************************
 * nvm_driver_stm_flash.c
 *
 * EXAMPLE -- nvmparams storage driver for STM32 internal flash.
 *
 * ****************************************************************************
 * THIS FILE SHIPS AS nvm_driver_stm_flash.c.example AND IS NOT COMPILED UNTIL
 * YOU RENAME IT. The double extension means no build system's source glob
 * picks it up by accident.
 * ****************************************************************************
 *
 * To use: rename to nvm_driver_stm_flash.c, either in place or (preferred)
 * after copying it into your own source directory, add it to your build, and
 * declare its two functions in your nvmparams_config.h. Then point a pool's
 * pfn_read / pfn_write at them.
 *
 * These example drivers are NOT part of the nvmparams module. Use one as-is,
 * modify it freely, or delete it and write your own anywhere you like. The
 * only thing nvmparams knows about a driver is the pointer you hand to
 * x_nvm_pool_init().
 *
 * ---------------------------------------------------------------------------
 * WHAT A DRIVER OWES, AND WHAT IT DOES NOT
 *
 * Owes:      move u32_size bytes between p_v_data and ux_address; validate its
 *            own parameters; report physical device access errors.
 * Does not:  check data integrity (nvmparams decides what is valid), and know
 *            anything about wear levelling (ux_address is already the final
 *            effective address).
 *
 * Return NVM_ERROR_NONE on success. Negative values are nvmparams' own codes.
 * POSITIVE values are yours to define as device-specific errors -- they reach
 * the caller unchanged, so a HAL status can survive to somewhere useful.
 * ---------------------------------------------------------------------------
 *
 * YOU MUST RESERVE THE FLASH REGION IN YOUR LINKER SCRIPT. See README.md; the
 * short version is a dedicated MEMORY region at the end of flash, a matching
 * (NOLOAD) section, and the main FLASH region shortened by the same amount.
 * Forgetting the last part is the classic error -- the regions overlap and the
 * linker happily places code where the pool will be erased.
 ******************************************************************************/

#include <string.h>

#include "main.h"                  /* -> stm32f1xx_hal.h */

#include "nvmparams.h"

/*----------------------------------------------------------------------------
 * STM32F1 flash programs a 16-BIT HALF-WORD at a time -- the native width of
 * its flash interface (PG bit + one half-word store). There is no ECC, so no
 * wider minimum exists; the HAL's WORD/DOUBLEWORD program types are just loops
 * of half-word writes. Programming half-words directly keeps the tail padding
 * to at most one byte.
 *
 * The granule is family-specific: G0/G4/L4/WB program doublewords, F1 programs
 * half-words, F4 bytes..words, H7 256-bit flash words. Porting this driver to
 * another family means revisiting this constant, the erase descriptor below,
 * and the program loop, and nothing else.
 *--------------------------------------------------------------------------*/

#define STM_FLASH_WRITE_GRANULE     2u

/******************************************************************************
 * nvm_error_t x_nvm_drv_stm_flash_read(*p_x_media)
 *
 * Internal flash is memory-mapped, so a read is a plain copy and cannot fail.
 ******************************************************************************/

nvm_error_t x_nvm_drv_stm_flash_read(const nvm_media_t *p_x_media)
{
    if ((p_x_media == NULL) || (p_x_media->p_v_data == NULL) || (p_x_media->u32_size == 0u))
    {
        return NVM_ERROR_PARAMETER;
    }

    memcpy(p_x_media->p_v_data, (const void *) p_x_media->ux_address, p_x_media->u32_size);

    return NVM_ERROR_NONE;
}

/******************************************************************************
 * nvm_error_t x_nvm_drv_stm_flash_write(*p_x_media)
 *
 * Erase the pages the pool occupies, then program it half-word by half-word.
 *
 * Notes:
 * The F1 HAL's erase descriptor takes a page ADDRESS (PageAddress), not the
 * page NUMBER the G0/G4 HAL wants, and the medium-density F103 is single-bank,
 * so no bank resolution is needed.
 *
 * The page count is DERIVED from the transfer size rather than assumed to be
 * one. A pool larger than a single page would otherwise be programmed into
 * flash that was never erased -- which fails silently in the sense that the
 * write "succeeds" and the data is wrong.
 *
 * An odd-sized tail is padded with 0xFF (the erased value), and the source is
 * copied into a local rather than cast to a uint16_t *, which would assume an
 * aligned buffer and read past its end on the final iteration.
 ******************************************************************************/

nvm_error_t x_nvm_drv_stm_flash_write(const nvm_media_t *p_x_media)
{
    FLASH_EraseInitTypeDef x_erase = {0};
    const uint8_t *p_u8_source;
    uint32_t u32_address;
    uint32_t u32_written;
    uint32_t u32_page_error = 0;
    HAL_StatusTypeDef x_hal = HAL_OK;

    if ((p_x_media == NULL) || (p_x_media->p_v_data == NULL) || (p_x_media->u32_size == 0u))
    {
        return NVM_ERROR_PARAMETER;
    }

    p_u8_source = (const uint8_t *) p_x_media->p_v_data;
    u32_address = (uint32_t) p_x_media->ux_address;

    x_erase.TypeErase   = FLASH_TYPEERASE_PAGES;
    x_erase.Banks       = FLASH_BANK_1;
    // Page-aligned base of the page holding the pool start.
    x_erase.PageAddress = u32_address & ~(FLASH_PAGE_SIZE - 1u);

    // Round UP from the page base: a pool that spills a single byte into a
    // second page still requires that page to be erased.
    x_erase.NbPages     = ((u32_address - x_erase.PageAddress) + p_x_media->u32_size
                           + FLASH_PAGE_SIZE - 1u) / FLASH_PAGE_SIZE;

    do
    {
        x_hal = HAL_FLASH_Unlock();
        if (x_hal != HAL_OK) break;

        x_hal = HAL_FLASHEx_Erase(&x_erase, &u32_page_error);
        if (x_hal != HAL_OK) break;

        for (u32_written = 0; u32_written < p_x_media->u32_size;
             u32_written += STM_FLASH_WRITE_GRANULE)
        {
            uint16_t u16_word = 0xFFFFu;                 /* pad with the erased value */
            uint32_t u32_remaining = p_x_media->u32_size - u32_written;
            uint32_t u32_chunk = (u32_remaining >= STM_FLASH_WRITE_GRANULE)
                                 ? STM_FLASH_WRITE_GRANULE : u32_remaining;

            memcpy(&u16_word, &p_u8_source[u32_written], u32_chunk);

            x_hal = HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD,
                                      u32_address + u32_written, u16_word);
            if (x_hal != HAL_OK) break;
        }
    }
    while (0);

    HAL_FLASH_Lock();

    return (x_hal == HAL_OK) ? NVM_ERROR_NONE : NVM_ERROR_DEVICE;
}
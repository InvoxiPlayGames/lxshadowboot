// Adapted from https://github.com/InvoxiPlayGames/xenon-bltool
#ifndef XENON_BOOTLOADER_H_
#define XENON_BOOTLOADER_H_

#include <stdint.h>
#include <stdbool.h>
#include "xecrypt.h"

typedef struct _onebl_globals {
    XECRYPT_RSAPUB_2048 ms_pubkey;
    uint64_t addr_post;
    uint64_t addr_61008; // what periph is this
    uint64_t addr_pcie;
    uint64_t addr_e1000000; // what is this too
    uint64_t addr_nand;
    uint64_t addr_base;
    uint64_t addr_sram;
    uint8_t onebl_key[0x10];
    char cb_salt[10];
} onebl_globals;

typedef struct _bootloader_header {
    uint16_t magic;
    uint16_t version;
    uint16_t pairing; // 0x8000 = devkit?
    uint16_t flags; // 0x0001 = mfg, 0x0800 = cba?
    uint32_t entrypoint;
    uint32_t size;
} bootloader_header;

typedef struct _bootloader_1bl_header {
    bootloader_header header;
    char copyright[0x80];
    uint8_t padding[0x6C];
    uint32_t globals_addr;
} bootloader_1bl_header;

// used by SC/3BL, XKE, etc
typedef struct _bootloader_generic_header {
    bootloader_header header;
    uint8_t key[0x10];
    XECRYPT_SIG signature;
} bootloader_generic_header;

typedef struct _bootloader_cb_header {
    bootloader_header header;
    uint8_t key[0x10];
    uint64_t args[4];
    XECRYPT_SIG signature;
    uint8_t globals[0x128]; // find out whats in here...
    XECRYPT_RSAPUB_2048 devkit_pubkey;
    uint8_t sc_key[0x10];
    char sc_salt[10];
    char sd_salt[10];
    uint8_t cd_cbb_hash[0x14]; // CB_A has CB_B hash, CB_B has CD hash
    uint8_t more_globals[0x10]; // more_globals[1] has LDV
} bootloader_cb_header;

typedef struct _bootloader_cd_header {
    bootloader_header header;
    uint8_t key[0x10];
    XECRYPT_SIG signature; // only valid on devkits
    uint8_t idk_yet[0x120]; // unused?
    char cf_salt[10];
    uint16_t unused2;
    uint8_t ce_hash[0x14];
} bootloader_cd_header;

typedef struct _bootloader_ce_header {
    bootloader_header header;
    uint8_t key[0x10];
    uint64_t target_address;
    uint32_t uncompressed_size;
    uint32_t unknown; // think this is unused
} bootloader_ce_header;

typedef struct _bootloader_cf_header {
    bootloader_header header;
    uint16_t base_ver;
    uint16_t base_flags; // unsure, 0x8000 for devkit
    uint16_t target_ver;
    uint16_t target_flags; // unsure, 0x8000 for devkit
    uint32_t unknown; // think this is unused
    uint32_t cg_size;
    uint8_t key[0x10];
    uint8_t pairing[0x200];
    XECRYPT_RSA signature;
    uint8_t cg_hmac[0x10];
    uint8_t cg_hash[0x14];
} bootloader_cf_header;

typedef struct _bootloader_cg_header {
    bootloader_header header;
    uint8_t key[0x10];
    uint32_t original_size;
    uint8_t original_hash[0x14];
    uint32_t new_size;
    uint8_t new_hash[0x14];
} bootloader_cg_header;

// from nand.h in xenon-bltool, copied here for lxshadowboot
typedef struct _xenon_nand_header {
    bootloader_header header; // entrypoint leads to CB
    char copyright[0x40];
    uint8_t unused[0x10];
    uint32_t kv_size;
    uint32_t cf_offset;
    int16_t patch_slots;
    uint16_t kv_version;
    uint32_t kv_addr;
    uint32_t patch_size;
    uint32_t smc_config_offset;
    uint32_t smc_boot_size;
    uint32_t smc_boot_offset;
} xenon_nand_header;

#endif

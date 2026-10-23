#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <debug.h>
#include <xenos/xenos.h>
#include <diskio/ata.h>
#include <input/input.h>
#include <console/console.h>
#include <diskio/disc_io.h>
#include <sys/iosupport.h>
#include <usb/usbmain.h>
#include <time/time.h>
#include <ppc/timebase.h>
#include <xenon_soc/xenon_power.h>
#include <xenon_smc/xenon_smc.h>
#include <elf/elf.h>
#include <dirent.h>
#include <unistd.h>
#include <xb360/xb360.h>
#include <crypt/rc4.h>
#include <crypt/hmac_sha1.h>
#include <ppc/register.h>
#include <ppc/cache.h>

#include "xenon-bootloader.h"
#include "lx_shutdown.h"

static void hexdump(void *buf, size_t len)
{
    for (size_t i = 0; i < len; i++)
    {
        printf("%02X ", ((uint8_t *)buf)[i]);
        if ((i % 0x20) == 0x1F)
            printf("\n");
    }
    if ((len % 0x20) != 0x1F)
        printf("\n");
}

// -- BEGIN code from xenon-bltool cb-handler.c

#define BE16(i) i
#define BE(i) i
#define BE64(i) i

bool cb_is_decrypted(uint8_t *cb_data) {
    bootloader_cb_header *hdr = (bootloader_cb_header *)cb_data;
    // this global is the start of a 64-bit address that ignores hrmor
    return (hdr->globals[0x110] == 0x80);
}

void cb_print_info(uint8_t *cb_data) {
    bootloader_cb_header *hdr = (bootloader_cb_header *)cb_data;
    char *indicator = ((BE16(hdr->header.magic) & 0xF000) == 0x5000) ? "SB" : "CB";
    // hacky detection for CBA but works, there is no SB_A
    if ((BE16(hdr->header.flags) & 0x800) == 0x800)
        indicator = "CB_A";
    if (hdr->signature.padding[0] == 0)
        indicator = "CB_B";
    printf("%s version: %i\n", indicator, BE16(hdr->header.version));
    printf("%s flags: 0x%x\n", indicator, BE(hdr->header.flags));
    printf("%s size: 0x%x\n", indicator, BE(hdr->header.size));
    printf("%s entrypoint: 0x%x\n", indicator, BE(hdr->header.entrypoint));
    if (cb_is_decrypted(cb_data)) {
        printf("%s LDV: %i\n", indicator, hdr->more_globals[1]);
        printf("%s next hash: ", indicator);
        hexdump(hdr->cd_cbb_hash, sizeof(hdr->cd_cbb_hash));
        // detect if we actually have a signature - CB_B doesn't
        //if (hdr->signature.padding[0] != 0)
        //    printf("%s signature: %s\n", indicator, cb_verify_signature(cb_data) ? "signed" : "invalid");
    } else {
        printf("%s is encrypted\n", indicator);
    }
}

void cb_decrypt(uint8_t *cb_data, uint8_t *onebl_key) {
    // adapted to use existing libxenon crypto funcs for lxshadowboot
    bootloader_cb_header *hdr = (bootloader_cb_header *)cb_data;
    uint8_t rc4_state[0x100] = {0};
    uint32_t size_aligned = (BE(hdr->header.size) + 0xF) & 0xFFFFFFF0;

    // the key is the key used to decrypt CBA
    HMAC_SHA1(onebl_key, hdr->key, hdr->key, sizeof(hdr->key));
    rc4_init(rc4_state, hdr->key, 0x10);

    // 0x20 = sizeof(bootloader_header), sizeof(hdr->key) - all content after &padding_or_args is encrypted
    rc4_crypt(rc4_state, (void *)&hdr->args, size_aligned - 0x20);
}

// -- END code from xenon-bltool cb-handler.c

// defined in lxshadowboot_asm.S
void hold_thread();
// takes real-mode pointers!
void boot_into_2bl(u32 entrypoint, u32 next_bl);

// libxenon maps the SOC (0x80000200_00000000) to 32-bit address (0x20000000)
#define SOC_MAP 0x20000000
// libxenon uses this as the base address
#define BASE_ADDR 0x80000000
// bs to convert a libxenon address into a real mode address
#define REAL_MEM(x) ((uint32_t)x - BASE_ADDR)

static onebl_globals _1bl_globals = {0};
int load_1bl_globals()
{
    bootloader_1bl_header onebl = {0};
    memcpy(&onebl, (void *)SOC_MAP, sizeof(bootloader_1bl_header));
    if (onebl.header.magic != 0x0341)
    {
        printf("invalid 1BL!\n");
        return -1;
    }
    memcpy(&_1bl_globals, (void *)SOC_MAP + onebl.globals_addr, sizeof(onebl_globals));
    return 0;
}

extern void prepare_sleep(uint64_t *save); // xenon_power.c
static unsigned char stack[5 * 0x1000];
void xenon_thread_sleep_shadowboot()
{
    uint64_t save[6];
    prepare_sleep(save); // equiv to HvpSaveThread
    hold_thread(); // equiv to HvpSleepThread
}

void core_hold(); // lxshadowboot_asm.S
void core_hold_end(); // lxshadowboot_asm.S - used to calculate function length

// the address to copy the shadowboot to in RAM
#define SHADOWBOOT_MEMTARGET 0x81000000

#define TWOBL_SRAM 0x10000 // start of SRAM in SOC block
#define TWOBL_TARGET 0x1000 // target in SRAM to copy to
#define SRAM_EXTENT 0xC000  // address 2BL_A relocates itself to, copy thread hold code just before this
int xenon_do_shadowboot(void *shadowboot, int size, uint16_t media_flags)
{
    // prepare 1bl globals for keys
    load_1bl_globals();

    // copy shadowboot to a place in ram
    // TODO is this necessary? also we should make sure nothing is allocated here
    void *sb_copy = (void *)SHADOWBOOT_MEMTARGET;
    memcpy(sb_copy, shadowboot, size);
    memdcbf(sb_copy, size);
    shadowboot = sb_copy;
    printf("Shadowboot at %p\n", shadowboot);

    // parse the shadowboot header
    xenon_nand_header *shadow = (xenon_nand_header *)shadowboot;
    if ((shadow->header.magic & 0x0F0F) != 0x0F0F)
    {
        printf("Invalid shadowboot file!\n");
        return -1;
    }
    printf("Shadowboot version: %i\n", shadow->header.version);

    // load the CB
    uint8_t *cb_buf = shadowboot + shadow->header.entrypoint;
    bootloader_cb_header *cb = (bootloader_cb_header *)cb_buf;
    uint8_t *next_buf = shadowboot + shadow->header.entrypoint + cb->header.size;
    // copy the 2BL into a new buffer so it can be patched safely
    cb_buf = malloc(cb->header.size);
    memcpy(cb_buf, cb, cb->header.size);
    cb = (bootloader_cb_header *)cb_buf;
    // decrypt the 2BL
    cb_decrypt(cb_buf, _1bl_globals.onebl_key);
    cb_print_info(cb_buf);
    // set the media flags
    cb->header.flags |= media_flags;

    // copy to SOC
    void *target = (void *)(SOC_MAP + TWOBL_SRAM + TWOBL_TARGET);
    memset(target, 0, 0x10000 - TWOBL_TARGET); // clear SRAM first
    memcpy(target, cb_buf, cb->header.size);
    // copy our thread holding code to SRAM
    void *hold_target = (void *)(SOC_MAP + TWOBL_SRAM + SRAM_EXTENT - ((uint32_t)core_hold_end - (uint32_t)core_hold));
    memcpy(hold_target, core_hold, (uint32_t)core_hold_end - (uint32_t)core_hold);
    //printf("Hold %p 0x%x\n", hold_target, (uint32_t)core_hold_end - (uint32_t)core_hold);
    uint32_t real_cb_entry = cb->header.entrypoint + TWOBL_TARGET;

    // quiesce the non-primary threads to be woken up by HV later
    printf("Putting other threads to sleep...\n");
    xenon_thread_startup();
    for (int i = 1; i < 6; i++)
    {
        xenon_run_thread_task(i, stack + i * 0x1000 - 0x100, xenon_thread_sleep_shadowboot);
        mdelay(250); // TODO actually get notified when the processor has slept
    }
    uint64_t save[6];
	prepare_sleep(save);
    mdelay(100);
    printf("All threads asleep!\n");

    // shut down hardware so it's in a clean slate for kernel to boot
    printf("Shutting down hardware...\n");
    shutdown_drivers(); // quiesce ethernet, USB
    setup_soc_fsb(); // does something the HV skips over if you're shadowbooting
    // TODO(Emma) add a hack to get xell shadowboot working post-universxell
    reinit_thread_irqs(0); // re-enable interrupts on this core for kernel (SE) to catch

    // gogogo
    memset((void *)(SOC_MAP + TWOBL_SRAM), 0, TWOBL_TARGET); // clear the upper SRAM
    printf("Jump in!\n");
    boot_into_2bl(real_cb_entry, REAL_MEM(next_buf));
    return 0;
}

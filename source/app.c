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

#include <libfat/fat.h>

// defined in lxshadowboot.c
#define MEDIA_SHADOWBOOT    0x200
#define MEDIA_SHADOWBOOT_CD 0x400
int xenon_do_shadowboot(void *shadowboot, int size, uint16_t media_flags);

// based on elf_runFromDisk in LibXenon
int shadowboot_runFromDisk(char *filename)
{
  int f = open(filename, O_RDONLY);
  if (f < 0) {
    return f;
  }

  struct stat s;
  stat(filename, &s);

  int size = s.st_size;
  void *buf = malloc(size);

  int r = read(f, buf, size);
  if (r < 0) {
    close(f);
    return r;
  }

  printf("Booting from %s\n", filename);
  xenon_do_shadowboot(buf, size, MEDIA_SHADOWBOOT);

  free(buf);

  return 0;
}

int main()
{
	xenos_init(VIDEO_MODE_AUTO);
	console_init();

  printf("\nlxshadowboot v0.001 by Emma (IPG)\n");
  printf("https://codeberg.org/InvoxiPlayGames/lxshadowboot\n\n");

	// load shadowboot from USB
	usb_init();
	usb_do_poll();
	// TODO(Emma): remove ATA init when libfat can exist without ATA code linked
	xenon_ata_init();
	fatInitDefault();
  // TODO(Emma): load from argv/load from same drive we booted from/load from TFTP if possible
	shadowboot_runFromDisk("uda0:/lxshadowboot.bin");

  printf("Couldn't load anything, bailing out!\n");

	return 0;
}

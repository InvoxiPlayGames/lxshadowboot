#include <stdint.h>
#include <pci/io.h>
#include <time/time.h>
#include <xenon_smc/xenon_smc.h>
#include <xenon_soc/xenon_io.h>

void setup_soc_fsb()
{
	// TODO whats this do
	std((volatile void *)0x20046100, 0x80021000ffffffff);
	std((volatile void *)0x20046000, 0x00000e00ffffffff);
}

void reinit_thread_irqs(int thread)
{
	// set up irqs for thread
	std((volatile void *)0x20050070 + (thread * 0x1000), 0x7C); // spurious vector = none
	std((volatile void *)0x20050008 + (thread * 0x1000), 0); // priority = all
	std((volatile void *)0x20050000 + (thread * 0x1000), 1<<thread); // thread ID
	// ACK all pending interrupts for thread
	while (1) {
		uint64_t irq = ld((volatile void *)0x20050050 + (thread * 0x1000));
		if (irq == 0x7C)
			break;
	}
	std((volatile void *)0x20050068 + (thread * 0x1000), 0); // EOI
}

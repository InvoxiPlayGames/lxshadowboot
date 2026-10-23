# lxshadowboot_asm.S
# for lxshadowboot by Emma
# based off ExShadowBoot by Mate

# Special purpose registers
.set	CTRLr,0x88
.set	CTRLw,0x98
.set	HSPRG0,0x130
.set	HSPRG1,0x131
.set	HRMOR,0x139
.set	LPCR,0x13e
.set	TSCR,0x399
.set	PPE_TLB_Index,0x3b3
.set	PPE_TLB_VPN,0x3b4
.set	PPE_TLB_RPN,0x3b5
.set	HID0,0x3f0
.set	HID1,0x3f1
.set	HID4,0x3f4
.set	HID6,0x3f9
.set	PIR,0x3ff

# Addresses to clear out of L2 cache to avoid HV reading stale data/crashing
.set	ProtPage0,0x62001b0000	# PROTDATA
.set	ProtPage1,0x6401f10000	# Hypervisor data
.set	ProtPage2,0x6601f20000	# XEX2 headers
.set	ProtPage3,0x6801f50000	# Pagetables
.set	ProtPage4,0x6a01f60000
.set	ProtPage5,0x6e01f30000
.set	ProtPage6,0x7601ee0000

# Load a 64-bit immediate into a register
.macro LOADIMM64 reg, val
	li		\reg,0
	ori		\reg,\reg,(\val >> 32) & 0xffff
	oris		\reg,\reg,(\val >> 48) & 0xffff
	rldicr		\reg,\reg,0x20,0x1f
	oris		\reg,\reg,(\val >> 16) & 0xffff
	ori		\reg,\reg,\val & 0xffff
.endm

#
# boot_into_2bl(u32 entrypoint, u32 next_bl)
# Expects 2BL to be in SRAM already.
#
.globl boot_into_2bl
boot_into_2bl:
    # Move our arguments into the correct registers
	mr.		%r25, %r3 	# 2BL entrypoint
	mr.		%r31, %r4	# 2BL_B/3BL address
    # Set the bit that ignores HRMOR if HRMOR is set
    li      %r4, 1
    sldi    %r4, %r4, 63
    or      %r31, %r31, %r4

	# Disable address translation, switch into 64-bit real-mode, and enable exceptions
	mfmsr	%r11
	# MSR{IR,DR} = 0
	li		%r12, 0x30
	andc	%r11, %r11, %r12
	# MSR{SF} = 1
	lis		%r12, 0x8000
	rldicr	%r12, %r12, 32, 31
	# MSR{EE} = 1
	ori		%r12, %r12, 0x8000
	or		%r11, %r11, %r12

	mtspr	%SRR1,%r11
	# Do a linked branch so we can get our current address in LR
	bl 1f
1:
	# lr = 1b
	mflr	%r11
	addi	%r11, %r11, 1f - 1b
	clrldi	%r11, %r11, 35	# real-mode-ise the instruction pointer
	mtspr	%SRR0, %r11
	rfid
1:
	# Print out which thread we're running on over UART
	mfspr	%r3, PIR
	addi	%r3, %r3, '0'
	bl output_char
	li		%r3, 'r'		# thread entered real-mode
	bl output_char

	# Clear HSPRG0 and HSPRG1
	li		%r0,0x0
	mtspr		HSPRG0,%r0
	mtspr		HSPRG1,%r0

	# Flush protected pages used for HV data
	LOADIMM64	%r9,ProtPage0
	LOADIMM64	%r8,ProtPage1
	LOADIMM64	%r7,ProtPage2
	LOADIMM64	%r6,ProtPage3
	LOADIMM64	%r5,ProtPage4
	LOADIMM64	%r4,ProtPage5
	LOADIMM64	%r3,ProtPage6

	li		%r11,0x200
	mtspr		%CTR,%r11
ProtFlushLoop:
	dcbf		0,%r9
	dcbf		0,%r8
	dcbf		0,%r7
	dcbf		0,%r6
	dcbf		0,%r5
	dcbf		0,%r4
	dcbf		0,%r3
	addi		%r9,%r9,0x80
	addi		%r8,%r8,0x80
	addi		%r7,%r7,0x80
	addi		%r6,%r6,0x80
	addi		%r5,%r5,0x80
	addi		%r4,%r4,0x80
	addi		%r3,%r3,0x80
	bdnz		ProtFlushLoop

	# Run without HRMOR since we're about to change it
	bl copy_hrmor_to_lr

	# Update HRMOR
	li		%r3,0x200
	rldicr		%r3,%r3,0x20,0x1f
	mtspr		HRMOR,%r3

	# Disable the L1 data cache
	mfspr		%r3,HID4
	# HID4{en_dway} = 0
	li		%r4,0x0
	rldimi		%r3,%r4,0x28,0x14
	isync
	mtspr		HID4,%r3
	sync		0x0
	isync

	# Enable the TLB
	mfspr		%r3,LPCR
	# LPCR{TL} = 1
	li		%r4,0x1
	rldimi		%r3,%r4,0xa,0x35
	isync
	mtspr		LPCR,%r3
	isync

	# Invalidate previous SLB entries
	slbia
	isync

	# Setup new SLB entries
	li		%r3,0x100
	lis		%r4,0x800
	slbmte		%r3,%r4
	isync

	# Set up HID1 and HID6 (if we're jumping on thread 0)
	mfspr	%r3, PIR
	cmpwi	%r3, 0
	bne 1f
	# TODO(Emma) dissect. these are hardcoded values used by HV/libxenon
	# this was just a hack to get 4BL to stop crashing
	LOADIMM64	%r3, 0x0001803800000000
	mtspr	HID6, %r3
	isync
	sync
	LOADIMM64	%r3, 0x9c30104000000000
	mtspr	HID1, %r3
	isync
	sync

1:
	# Invalide previous TLB entries
	li		%r3,0xc00
	li		%r4,0x100
	mtspr		%CTR,%r4
1:
	tlbiel		%r3, 0
	addi		%r3,%r3,0x1000
	bdnz		1b
	eieio
	ptesync

	# Setup new TLB entry
	# 0x0200_0000 -> CPU SRAM
	li		%r3,0x208
	li		%r4,0x200
	rldicr		%r4,%r4,0x20,0x1f
	oris		%r4,%r4,0x1
	ori		%r4,%r4,0x1b3
	li		%r5,0x205
	mtspr		PPE_TLB_Index,%r3
	mtspr		PPE_TLB_RPN,%r4
	isync
	mtspr		PPE_TLB_VPN,%r5
	isync

	# Zero and flush out physical memory
	# 0x80000000_00400000 - 0x80000000_00500000
	# TODO(Emma): why do we do this? official HV does
	lis		%r3,-0x8000
	rldicr		%r3,%r3,0x20,0x1f
	oris		%r3,%r3,0x40
	li		%r4,0x2000
	mtspr		%CTR,%r4
1:
	dcbz		0,%r3
	dcbf		0,%r3
	addi		%r3,%r3,0x80
	bdnz		1b
	sync
	isync

	li		%r3, 'j'		# thread is about to jump!
	bl output_char
	li		%r3, '\r'
	bl output_char
	li		%r3, '\n'
	bl output_char

	# r25 is set to our entrypoint so dont clear it
	# TODO: fetch these arguments from 2BL but they aren't used so blah
	# r26 = pointer to 2bl (set to 0 by 1BL)
	LOADIMM64	%r26, 0x8000020000011000
	li		%r27, 0
	li		%r28, 0
	li		%r29, 0
	li		%r30, 0
	# r31 is the address of the next bootloader in memory (set earlier)

	# Jump to the 2BL entrypoint in the translated memory space
	addis		%r4,%r25,0x200	# 0x0200_{entrypoint}
	mtspr		%SRR0,%r4
	
	# Re-enable instruction relocation
	# MSR{IR} = 1
	mfmsr		%r5
	ori			%r5, %r5, 0x0020
	mtspr		%SRR1, %r5

	# Jump in!
	rfid

#
# copy_hrmor_to_lr()
# Copies the current HRMOR register to the LR and branches to it.
# This function is called to make sure the HRMOR can be changed without
#  breaking our current execution flow.
# Clobbers r3, r4 and r5
#
copy_hrmor_to_lr:
	mfspr		%r4,%LR
	mfspr		%r3,HRMOR
	li			%r5,0x1
	or			%r3,%r3,%r4
	rldimi		%r3,%r5,0x3f,0x0	# set HRMOR ignore bit 0x80000000_00000000
	mtspr		%LR,%r3
	blr

#
# output_char(u8 char)
# Outputs an 8-byte character over UART.
# Clobbers r4 and r5.
#
output_char:
	# write to UART
	li		%r5, 0x200
	oris	%r5, %r5, 0x8000
	sldi	%r5, %r5, 32
	oris	%r5, %r5, 0xEA00		#;  %r24 = 80000000_EA000000
	# wait til ready
1:
	lwz		%r4, 0x1018(%r5)
	andis.	%r4, %r4, 0x0200
	beq		1b
	# output char
	rlwinm	%r3, %r3, 24, 0, 7
	stw		%r3, 0x1014(%r5)
	blr

#
# hold_thread()
# Puts the current thread to sleep.
# Clobbers??? registers, but the thread itself is being put to sleep.
#
.globl hold_thread
hold_thread:
	# Get the thread ID
	mfspr	%r31, PIR

	# Clear HSPRG0 and HSPRG1
	li		%r0,0x0
	mtspr		HSPRG0,%r0
	mtspr		HSPRG1,%r0
	
	# Check if physical thread or logical thread
	andi.		%r0,%r31,0x1
	beq		hold_physical_thread

	# Print to UART what thread we're putting to sleep
	addi	%r3, %r31, '0'
	bl output_char
	li		%r3, 'g'		# gn, going 2 bed
	bl output_char
	li		%r3, 'n'
	bl output_char
	li		%r3, '\r'
	bl output_char
	li		%r3, '\n'
	bl output_char

	# Halt logical threads (SMT) here
	b thread_hold_loop

	# Set up the physical thread for being held
hold_physical_thread:
	# Jump into where core_hold gets copied into SRAM
	# 0xC000 must match SRAM_EXTENT in lxshadowboot.c
	li %r3, 0
	ori %r3, %r3, 0xC000
	subi %r3, %r3, core_hold_end - core_hold
	b boot_into_2bl

#
# core_hold()
# This gets copied into SRAM from lxshadowboot.c into SRAM_EXTENT
#
.globl core_hold
.globl thread_hold_loop
.globl core_hold_end
core_hold:
	li			%r3, 0
	sync
	mtspr		HID1,%r3
	sync
	isync

	# Enable external interrupts on the core so it can be awoken in the future
	# TSCR{WEXT} = 1
	mfspr		%r3,TSCR
	oris		%r3,%r3,0x10
	mtspr		TSCR,%r3
	
thread_hold_loop:
	# This sets TE{0,1} to 0 which will suspend the running thread
	li		%r0, 0
	mtspr	CTRLw, %r0
	b thread_hold_loop

core_hold_end:
	nop
	# the NOP exists to put some padding so 2 functions don't end up with the same addy
	# makes debugging easier

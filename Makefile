# Docker: docker run --rm -v "$PWD:/work" -w /work phantom-os-build make run

CROSS   := x86_64-elf-
CC      := $(CROSS)gcc
LD      := $(CROSS)ld
OBJCOPY := $(CROSS)objcopy
ASM     := nasm
QEMU    := qemu-system-x86_64

STAGE2_RESERVED_SECTORS := 16
KERNEL_LBA              := 17

CFLAGS  := -ffreestanding -fno-stack-protector -mno-red-zone -nostdlib -fno-pie \
           -Wall -Wextra -O2 -mcmodel=kernel -mgeneral-regs-only -Isrc
LDFLAGS := -nostdlib -static -z max-page-size=0x1000 -T targets/x86_64/linker.ld

BUILD := build

.PHONY: all clean run dirs

all: dirs $(BUILD)/os.img

dirs:
	mkdir -p $(BUILD)

$(BUILD)/start.o: src/kernel/start.asm
	$(ASM) -f elf64 -o $@ $<

$(BUILD)/kernel.o: src/kernel/kernel.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/vga.o: src/drivers/vga.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/keyboard.o: src/drivers/keyboard.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/printk.o: src/kernel/printk.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/idt.o: src/kernel/idt.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/tss.o: src/kernel/tss.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/intr_asm.o: boot/intr.asm
	$(ASM) -f elf64 -o $@ $<

$(BUILD)/irq0_entry.o: boot/irq0_entry.asm
	$(ASM) -f elf64 -o $@ $<

$(BUILD)/intr.o: src/kernel/intr.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/pic.o: src/kernel/pic.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/pmm.o: src/kernel/pmm.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/vmm.o: src/kernel/vmm.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/kmalloc.o: src/kernel/kmalloc.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/task.o: src/kernel/task.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/context_switch.o: src/kernel/context_switch.asm
	$(ASM) -f elf64 -o $@ $<

$(BUILD)/user.bin: user/user_prog.asm
	$(ASM) -f bin -o $@ $<

$(BUILD)/syscall_asm.o: boot/syscall_entry.asm
	$(ASM) -f elf64 -o $@ $<

$(BUILD)/user_blob.o: boot/user_blob.asm $(BUILD)/user.bin
	$(ASM) -f elf64 -o $@ boot/user_blob.asm

$(BUILD)/syscall.o: src/kernel/syscall.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/uaccess.o: src/kernel/uaccess.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/usercopy.o: src/kernel/usercopy.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/kernel.elf: $(BUILD)/start.o $(BUILD)/kernel.o $(BUILD)/vga.o $(BUILD)/keyboard.o $(BUILD)/printk.o \
	$(BUILD)/pmm.o $(BUILD)/vmm.o $(BUILD)/kmalloc.o $(BUILD)/task.o $(BUILD)/context_switch.o \
	$(BUILD)/tss.o $(BUILD)/idt.o $(BUILD)/intr.o $(BUILD)/intr_asm.o $(BUILD)/irq0_entry.o $(BUILD)/pic.o \
	$(BUILD)/syscall.o $(BUILD)/syscall_asm.o $(BUILD)/user_blob.o $(BUILD)/uaccess.o $(BUILD)/usercopy.o
	$(LD) $(LDFLAGS) -o $@ $^

$(BUILD)/kernel.bin: $(BUILD)/kernel.elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/stage2.bin: boot/long_mode.asm boot/gdt.asm $(BUILD)/kernel.bin
	SECT=$$(expr \( `wc -c < $(BUILD)/kernel.bin` + 511 \) / 512); \
	$(ASM) -f bin -o $@ -I boot \
		-DKERNEL_LBA=$(KERNEL_LBA) \
		-DKERNEL_SECTORS=$$SECT \
		boot/long_mode.asm

$(BUILD)/boot.bin: boot/boot.asm
	$(ASM) -f bin -o $@ -DSTAGE2_RESERVED_SECTORS=$(STAGE2_RESERVED_SECTORS) $<

$(BUILD)/os.img: $(BUILD)/boot.bin $(BUILD)/stage2.bin $(BUILD)/kernel.bin
	dd if=/dev/zero bs=512 count=$(KERNEL_LBA) of=$@ 2>/dev/null
	dd if=$(BUILD)/boot.bin of=$@ bs=512 count=1 conv=notrunc 2>/dev/null
	dd if=$(BUILD)/stage2.bin of=$@ bs=512 seek=1 conv=notrunc 2>/dev/null
	dd if=$(BUILD)/kernel.bin of=$@ bs=512 seek=$(KERNEL_LBA) conv=notrunc 2>/dev/null

clean:
	rm -rf $(BUILD)

run: $(BUILD)/os.img
	$(QEMU) -drive format=raw,file=$(BUILD)/os.img -m 128M -monitor stdio -no-reboot

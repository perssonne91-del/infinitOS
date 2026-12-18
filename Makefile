BUILD := build
ISO_ROOT := $(BUILD)/iso_root
KERNEL := $(BUILD)/kernel.elf

CC := clang
LD := ld.lld
CFLAGS := --target=x86_64-unknown-none-elf -std=c11 -O2 -Wall -Wextra -ffreestanding -fno-stack-protector -fno-pic -fno-plt -mno-red-zone -mgeneral-regs-only -mcmodel=kernel -DINFINITOS_KERNEL -Isrc/mm
LDFLAGS := -nostdlib -static -z max-page-size=0x1000 -T linker.ld

.PHONY: all clean iso
all: iso

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/kernel.o: src/kernel.c src/mm/pmm.h src/mm/vmm.h src/fs/vfs.h src/fs/ramdisk.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/pmm.o: src/mm/pmm.c src/mm/pmm.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/vmm.o: src/mm/vmm.c src/mm/vmm.h src/mm/pmm.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/vfs.o: src/fs/vfs.c src/fs/vfs.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/ramdisk.o: src/fs/ramdisk.c src/fs/ramdisk.h src/fs/vfs.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(KERNEL): $(BUILD)/kernel.o $(BUILD)/pmm.o $(BUILD)/vmm.o $(BUILD)/vfs.o $(BUILD)/ramdisk.o linker.ld
	$(LD) $(LDFLAGS) -o $@ $(BUILD)/kernel.o $(BUILD)/pmm.o $(BUILD)/vmm.o $(BUILD)/vfs.o $(BUILD)/ramdisk.o

iso: $(KERNEL)
	test -d limine
	rm -rf $(ISO_ROOT)
	mkdir -p $(ISO_ROOT)/boot/limine $(ISO_ROOT)/EFI/BOOT
	cp $(KERNEL) $(ISO_ROOT)/boot/kernel.elf
	cp limine.conf $(ISO_ROOT)/boot/limine/limine.conf
	cp limine/limine-bios.sys $(ISO_ROOT)/boot/limine/
	cp limine/limine-bios-cd.bin $(ISO_ROOT)/boot/limine/
	cp limine/limine-uefi-cd.bin $(ISO_ROOT)/boot/limine/
	cp limine/BOOTX64.EFI $(ISO_ROOT)/EFI/BOOT/
	xorriso -as mkisofs -R -r -J -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table --efi-boot boot/limine/limine-uefi-cd.bin -efi-boot-part --efi-boot-image --protective-msdos-label $(ISO_ROOT) -o $(BUILD)/infinitOS.iso
	limine/limine bios-install $(BUILD)/infinitOS.iso

clean:
	rm -rf $(BUILD)

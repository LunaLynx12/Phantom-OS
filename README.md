<div align="center">

<p align="center">
  <img src="docs/screenshot.png" alt="Phantom OS" width="720" />
</p>


# Phantom OS

Educational **x86-64** hobby kernel: MBR → protected mode → long mode → identity paging → ring-3 user demo with **SYSCALL/SYSRET**, minimal IRQ path, and VMM hooks.

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-x86__64-lightgrey.svg)](https://github.com)

</div>

---

## Features

| Area | Notes |
|------|--------|
| **Boot** | Stage 1 MBR, stage 2 loader, ELF-less kernel blob @ 1 MiB |
| **Long mode** | PAE, `EFER.LME`, paging; boot IDT/GDT/TSS before handoff |
| **Kernel** | GDT, TSS, IDT, PIC remap, PIT, `printk`, PMM, kmalloc, VMM |
| **User mode** | Separate address space, shared lower half; demo syscall + spin |
| **Interrupts** | Dedicated IRQ0 stub; exception dispatch |

## Requirements

- **NASM**, **GNU binutils** / **gcc** cross-compiler **`x86_64-elf-*`**, **qemu-system-x86_64**  
- Or **Docker** (see below) so you don’t install the toolchain on the host.

## Quick start (Docker)

```bash
docker build -t phantom-os-build ./buildenv

docker run --rm -v "$PWD:/work" -w /work phantom-os-build make clean all
qemu-system-x86_64 -drive format=raw,file=build/os.img -m 128M -monitor stdio -no-reboot
```

Windows (PowerShell), same idea:

```powershell
docker build -t phantom-os-build .\buildenv
docker run --rm -v "${PWD}:/work" -w /work phantom-os-build make clean all
```

## Native build

Install a **x86_64-elf** toolchain and **NASM**, then:

```bash
make clean all
make run    # QEMU + monitor
```

Artifacts:

- `build/os.img` — bootable raw image  
- `build/kernel.elf` — linked kernel (debug)

## Project layout

```
boot/          # MBR, stage2, GDT, IDT bootstraps, syscall entry, IRQ0 stub
src/kernel/    # Core: main, IDT, ISR, tasks, syscall, VMM, kmalloc, …
src/drivers/   # VGA, keyboard
user/          # Minimal ring-3 test program
targets/       # Linker script
buildenv/      # Dockerfile for reproducible builds
```

## Debugging

```bash
qemu-system-x86_64 -drive format=raw,file=build/os.img -m 128M \
  -d int,cpu_reset -no-reboot -D qemu.log
```

## License

MIT - see [LICENSE](LICENSE) if present; otherwise consider adding one.

## Acknowledgements

Built as a learning project. Concepts align with common OS course material (xv6-style bring-up, Intel SDM flows).

# Кросс-компиляция в ULang++

[English](cross-compilation_EN.md) | [Русский](cross-compilation_RU.md)

ULang++ — это самодостаточный нативный AOT-компилятор на C++. Он умеет кросс-компилировать под множество платформ **без внешних тулчейнов** (нет gcc, clang, ld, Windows SDK на машине сборки).

## Поддерживаемые цели кросс-компиляции

| Хост сборки | Целевая платформа | Архитектура | Формат выходного файла |
|---|---|---|---|
| Linux x86_64 | Linux | x86_64, arm64 | ELF64 |
| Linux x86_64 | Windows | x86_64, arm64 | PE32+ |
| Linux x86_64 | UEFI | x86_64, arm64 | EFI Application |
| Linux x86_64 | Bare-metal | x86_64, arm64 | Multiboot ELF / Raw |
| Windows x86_64 | Windows | x86_64, arm64 | PE32+ |
| Windows x86_64 | Linux | x86_64, arm64 | ELF64 |
| Windows x86_64 | UEFI | x86_64, arm64 | EFI Application |
| Windows x86_64 | Bare-metal | x86_64, arm64 | Multiboot ELF / Raw |

## Использование

```bash
# Кросс-компиляция Linux -> Windows
ulang++ build --target windows/amd64 -o app.exe main.upp

# Кросс-компиляция Windows -> Linux ARM64
ulang++ build --target linux/arm64 -o app main.upp

# Кросс-компиляция в UEFI (с любого хоста)
ulang++ build --target linux/amd64/efi -o BOOTX64.EFI boot.upp

# Кросс-компиляция bare-metal ядра (freestanding x86-64 -> Multiboot ELF)
ulang++ build --target linux/amd64/freestanding -o kernel.elf kernel.upp

# Явное указание архитектуры
ulang++ build --arch arm64 --target linux/amd64 -o app main.upp
```

Строки target сопоставляются по подстроке. Target с `efi`/`uefi` выбирает UEFI; target с `freestanding`/`baremetal`/`kernel` входит в freestanding-ветку (x86-64 вызывает писатель Multiboot ELF, ARM64 пишет freestanding ELF, а `raw`/`bin` в target выбирает сырой вывод). Target вроде `linux/amd64/multiboot` без `freestanding`/`kernel` сейчас попадает в обычный hosted путь.

## Как это работает

Компилятор содержит встроенные:
- **PE32+ writer** (Windows exe/DLL, UEFI)
- **ELF64 writer** (Linux exe/SO, Multiboot ядра)
- **ELF32 writer** (32-битный Linux, legacy)
- **ARM64 codegen** (AArch64)
- **x86-64 codegen** (AMD64)
- **x86-32 codegen** (i386, только Linux)

Никаких рантайм-стабов, VM-байткода или внешних линкеров не требуется. Компилятор напрямую генерирует нативный машинный код и форматы контейнеров.

## Стандартная библиотека

При кросс-компиляции под хостовые таргеты (`windows/amd64`, `linux/amd64` и др.) стандартная библиотека подключается автоматически. Для bare-metal целей (`freestanding`/`kernel` и `efi`) используйте только freestanding-совместимые модули (`std.cpu`, `std.mem`, `std.io`, `hw.*`); hosted-модули ОС из `sys.*` в bare-metal образе недоступны.

## Примеры

```bash
# На Linux, собираем Windows 64-bit exe
ulang++ build --target windows/amd64 main.upp

# На Windows, собираем Linux 64-bit ELF
ulang++ build --target linux/amd64 main.upp

# На Linux, собираем ARM64 Linux бинарник
ulang++ build --arch arm64 --target linux/amd64 main.upp

# Собираем UEFI загрузчик
ulang++ build --target linux/amd64/efi -o BOOTX64.EFI boot.upp

# Собираем Multiboot ядро для QEMU/GRUB
ulang++ build --target linux/amd64/freestanding -o kernel.elf kernel.upp
```

## Проверка

Тестирование кросс-скомпилированных бинарников через QEMU:

```bash
# Тест Windows exe на Linux
wine app.exe

# Тест Linux ARM64 на x86_64
qemu-aarch64 ./app

# Тест Multiboot ядра
qemu-system-x86_64 -kernel kernel.elf -display none -serial stdio

# Тест UEFI приложения
qemu-system-x86_64 -drive if=pflash,format=raw,readonly=on,file=OVMF_CODE.fd \
  -drive if=pflash,format=raw,file=OVMF_VARS.fd \
  -drive format=raw,file=fat:uefi:ESP -nographic
```

# Bongo Cat — STM32F103RE / SSD1306 OLED

A port of [SukunDev/bongo-cat](https://github.com/SukunDev/bongo-cat) (originally
ESP32-C3 + Arduino) to a **NUCLEO board with an STM32F103RE**, driving a
**128×64 SSD1306 I²C OLED** with the bare STM32 HAL (no Arduino / Adafruit).

The four original animation frames (128×40, 1-bpp) are reused verbatim.

| idle | left tap | right tap | both |
|------|----------|-----------|------|
| ![paws on air](docs/frame_paws_on_air.png) | ![left paw](docs/frame_left_paw_on_table.png) | ![right paw](docs/frame_right_paw_on_table.png) | ![both paws](docs/frame_paws_on_table.png) |

_Previews rendered as they appear on the 128×64 OLED. Regenerate with
`./tools/render_frames.sh`; an ASCII version is in [`docs/frames.txt`](docs/frames.txt)._
 Instead of
a PC keyboard bridge, the paws are driven two ways, which combine:

- the Nucleo's on-board **USER button (B1)** — each press taps a paw, alternating
  left / right, and rapid presses put **both** paws down (momentary); and
- **UART** `L`/`l`/`R`/`r` over the ST-Link virtual COM port — hold/release each
  paw, matching the original firmware's serial protocol.

A paw is shown down if the button **or** the UART says so. The green **LD2** LED
lights while a paw is on the table.

## Hardware

| Signal      | STM32 pin | Notes                                             |
|-------------|-----------|---------------------------------------------------|
| I²C1 SCL    | **PB6**   | to OLED `SCL`                                      |
| I²C1 SDA    | **PB7**   | to OLED `SDA`                                      |
| OLED VCC    | 3V3       | Nucleo 3V3 pin                                     |
| OLED GND    | GND       | common ground                                     |
| USER button | PC13 (B1) | on-board blue button, active-low, internal pull-up |
| Status LED  | PA5 (LD2) | on-board green LED                                 |
| USART2 TX   | PA2       | to ST-Link virtual COM (no external wiring needed) |
| USART2 RX   | PA3       | from ST-Link virtual COM                           |

- SSD1306 I²C address: **0x3C**, bus speed **400 kHz**.
- PB6/PB7 are the default (non-remapped) I²C1 pins, broken out on the Nucleo-64
  morpho header (**CN10**). If you would rather wire to the Arduino-style I²C header
  (**D15/D14 = PB8/PB9**), move the pins in the `.ioc`, enable the I²C1 remap
  (`__HAL_AFIO_REMAP_I2C1_ENABLE()`), and update `MX_I2C1_Init`.
- Most SSD1306 breakouts include their own pull-ups on SDA/SCL. If yours does not,
  add ~4.7 kΩ pull-ups to 3V3.

## Build & flash (STM32CubeIDE)

The repo carries the **application code** plus the CubeMX project file
(`bongo-cat-stm32.ioc`). The HAL drivers, startup file, linker script, and the
generated framework glue are pulled in by CubeIDE from the `.ioc` — that keeps the
repo small and lets you re-target easily.

1. Open **STM32CubeIDE** → *File ▸ Open Projects from File System…* and select this
   folder (or double-click `bongo-cat-stm32.ioc`).
2. When prompted, let CubeMX **generate code**. This downloads the STM32Cube FW_F1
   pack (if needed) and creates `Drivers/`, `startup_stm32f103xe.s`, the
   `STM32F103RETX_FLASH.ld` linker script, and the generated `stm32f1xx_*` files.
   - The hand-written logic lives inside `/* USER CODE BEGIN … */` blocks in
     [`Core/Src/main.c`](Core/Src/main.c), so regeneration preserves it.
   - [`Core/Src/ssd1306.c`](Core/Src/ssd1306.c) and the frame data in
     [`Core/Inc/bongo_frames.h`](Core/Inc/bongo_frames.h) are standalone files
     CubeMX never touches.
3. **Build** (hammer icon).
4. Connect the Nucleo over USB and **Run** (flashes via the on-board ST-Link).

> If you prefer not to use CubeMX at all, create a new STM32F103RETx project in your
> toolchain, add `Core/Src/main.c`, `Core/Src/ssd1306.c`, and the headers in
> `Core/Inc/`, and make sure CubeMX-equivalent init exists (or that
> `HAL_I2C_MspInit` configures PB6/PB7 as AF open-drain — the generated MSP does this).

## Flashing without ST-Link (UART1 bootloader)

No ST-Link? The STM32F103's built-in ROM bootloader can read and write flash over a
plain 3.3 V USB-to-serial adapter. On this family the bootloader speaks **only USART1
on PA9 (TX) / PA10 (RX)** — those pins are left free by this firmware (the app uses
USART2 on PA2/PA3), so the two never collide.

**Wiring** (3.3 V logic — do **not** use a 5 V adapter):

| USB-serial adapter | STM32 pin |
|--------------------|-----------|
| RX                 | PA9  (USART1_TX) |
| TX                 | PA10 (USART1_RX) |
| GND                | GND       |
| 3V3 (optional)     | 3V3, if not otherwise powered |

**Enter the bootloader:** set **BOOT0 = HIGH**, **BOOT1 = LOW**, then press reset.

- On a **bare STM32F103RE**, pull BOOT0 to VDD (a jumper or button); BOOT1 is normally
  tied low already.
- On a **Nucleo** board BOOT0 is broken out on the header but is usually held low by an
  on-board resistor/solder bridge, so you may need the BOOT0 jumper/pin (or a small
  board mod) to pull it high at reset. (This BOOT0 dance is exactly what the on-board
  ST-Link saves you from — which is why SWD is the default path above.)

**Write / verify** with open-source [`stm32flash`](https://sourceforge.net/projects/stm32flash/):

```bash
# build produces a .bin, e.g. Debug/bongo-cat-stm32.bin
stm32flash -w bongo-cat-stm32.bin -v -g 0x08000000 /dev/tty.usbserial-XXXX
```

**Read the current firmware back out** (default read protection is off, so this works):

```bash
stm32flash -r readback.bin /dev/tty.usbserial-XXXX
```

`stm32flash` handles the bootloader's 8-**E**-1 framing and `0x7F` init byte
automatically. STM32CubeProgrammer in **UART** mode works too. After flashing, set
**BOOT0 = LOW** and reset to run the app.

> Keep USART1/PA9/PA10 reserved for the bootloader — don't add a USART1 peripheral to
> the application later, or it will fight the ROM bootloader for those pins.

## Behavior

- On boot: SSD1306 init, then the idle frame (both paws raised), centered vertically.
- Each debounced button press taps the next paw (left, then right, then left…),
  holding it down for ~110 ms.
- Press quickly and both paws land together (`paws_on_table`).
- Over UART (**115200 8N1** on the ST-Link virtual COM port), send `L` to hold the
  left paw down and `l` to raise it; `R` / `r` for the right paw. A short banner is
  printed at boot. Button taps and UART holds combine.
- The panel only redraws on an actual state change (flicker-free, matching the
  original firmware's approach).
- If the display does not ACK on I²C at startup, LD2 blinks fast so the failure is
  visible without a debugger.

## Clock

`SystemClock_Config` runs the core at **64 MHz from the internal HSI** (HSI/2 → PLL×16),
so no external crystal is required — it works on a bare STM32F103RE as well as the
Nucleo board. I²C1 is on the 32 MHz APB1 bus.

## Layout

```
bongo-cat-stm32/
├── bongo-cat-stm32.ioc      # CubeMX config (STM32F103RETx, LQFP64)
├── Core/
│   ├── Inc/
│   │   ├── main.h           # pin defines (B1, LD2)
│   │   ├── ssd1306.h        # OLED driver API
│   │   └── bongo_frames.h   # 4× 128×40 1-bpp frames (ported)
│   └── Src/
│       ├── main.c           # clock/GPIO/I2C/UART init + paw state machine
│       └── ssd1306.c        # HAL I2C SSD1306 driver + frame buffer
└── README.md
```

## Credits

Animation frames and original concept: [SukunDev/bongo-cat](https://github.com/SukunDev/bongo-cat).

# WLED Bus Types and Configuration Parameters

Sources: `wled00/const.h`, `wled00/bus_manager.h`, `wled00/data/settings_leds.htm`, `wled00/xml.cpp`, `wled00/cfg.cpp`

---

## Bus Types

### Digital Clockless (1-pin) — types 16–31

| Value | Constant | UI Label | Channels |
|-------|----------|----------|----------|
| 18 | `TYPE_WS2812_1CH` | *(unused)* | 1ch White |
| 19 | `TYPE_WS2812_1CH_X3` | WS2811 White | White ×3/IC |
| 20 | `TYPE_WS2812_2CH_X3` | *(internal)* | CCT ×3-zone |
| 21 | `TYPE_WS2812_WWA` | *(internal)* | Amber+WW+CW |
| 22 | `TYPE_WS2812_RGB` | WS281x *(default)* | RGB |
| 23 | `TYPE_GS8608` | *(internal)* | RGB |
| 24 | `TYPE_WS2811_400KHZ` | 400kHz | RGB |
| 25 | `TYPE_TM1829` | TM1829 | RGB |
| 26 | `TYPE_UCS8903` | UCS8903 | RGB (16-bit) |
| 29 | `TYPE_UCS8904` | UCS8904 RGBW | RGBW (16-bit) |
| 30 | `TYPE_SK6812_RGBW` | SK6812/WS2814 RGBW | RGBW |
| 31 | `TYPE_TM1814` | TM1814 | RGBW, always-refresh |

### Analog / PWM — types 40–45

| Value | Constant | UI Label | # Pins |
|-------|----------|----------|--------|
| 40 | `TYPE_ONOFF` | On/Off | 1 |
| 41 | `TYPE_ANALOG_1CH` | PWM White | 1 |
| 42 | `TYPE_ANALOG_2CH` | PWM CCT | 2 |
| 43 | `TYPE_ANALOG_3CH` | PWM RGB | 3 |
| 44 | `TYPE_ANALOG_4CH` | PWM RGBW | 4 |
| 45 | `TYPE_ANALOG_5CH` | PWM RGB+CCT | 5 |

### Digital SPI / 2-pin (data + clock) — types 50–54

| Value | Constant | UI Label |
|-------|----------|----------|
| 50 | `TYPE_WS2801` | WS2801 |
| 51 | `TYPE_APA102` | APA102 |
| 52 | `TYPE_LPD8806` | LPD8806 |
| 53 | `TYPE_P9813` | P9813 |
| 54 | `TYPE_LPD6803` | LPD6803 |

### Network Virtual — types 80–88

| Value | Constant | UI Label |
|-------|----------|----------|
| 80 | `TYPE_NET_DDP_RGB` | DDP RGB (network) |
| 81 | `TYPE_NET_E131_RGB` | E1.31 RGB *(hidden in UI)* |
| 82 | `TYPE_NET_ARTNET_RGB` | Art-Net RGB (network) |
| 83 | `TYPE_NET_ARTNET_RGBW` | Art-Net RGBW (network) |
| 88 | `TYPE_NET_DDP_RGBW` | DDP RGBW (network) |

### HUB75 Matrix (ESP32 only) — types 101–108

| Value | UI Label |
|-------|----------|
| 101 | Hub75Matrix 32×32 |
| 102 | Hub75Matrix 64×32 |
| 103 | Hub75Matrix 64×64 |
| 104 | Hub75Matrix 128×64 |
| 105 | Hub75Matrix 32×32 (Outdoor 8S) |
| 106 | Hub75Matrix 64×32 (Outdoor 8S) |
| 107 | Hub75Matrix 64×64 (Outdoor 16S) |
| 108 | Hub75Matrix 128×64 (Outdoor 16S) |

---

## Configuration Parameters

Each bus entry is stored in `cfg.json` under `hw.led.ins[]`. The corresponding UI form fields are named `{KEY}{busIndex}` (e.g. `LT0`, `LT1`, …).

### Universal parameters (all bus types)

| JSON key | Form field | Type | Description |
|----------|------------|------|-------------|
| `type` | `LT{n}` | uint8 | Bus type ID (values above) |
| `start` | `LS{n}` | uint16 | Start LED index in the global strip |
| `len` | `LC{n}` | uint16 | LED count (1 for analog; omitted for HUB75) |
| `pin` | `L0{n}`–`L4{n}` | array | GPIO pins — count varies by type (see table below) |
| `order` | `CO{n}` / `WO{n}` | uint8 | Color order in lower nibble (0=GRB … 5=GBR); white-swap option in upper nibble |
| `rev` | `CV{n}` | bool | Reversed / rotated 180° *(analog: inverted output; HUB75: inverted clock phase)* |
| `skip` | `SL{n}` | uint8 | Skip N first LEDs *(hidden for virtual/analog)* |
| `ref` | `RF{n}` | bool | Off-refresh required *(forced on for TM1814; relabeled "Single-cycle latch blanking" for HUB75)* |
| `rgbwm` | `AW{n}` | uint8 | RGBW auto-white mode: 0=None, 1=Brighter, 2=Accurate, 3=Dual, 4=Max |
| `freq` | `SP{n}` | uint16 | Clock/frequency — **kHz for SPI** (index 0=1 MHz, 1=2 MHz, 2=5 MHz, 3=10 MHz, 4=20 MHz, 5=40 MHz MAX, 6=60 MHz overspeed); **index for PWM** (0=÷3, 1=÷2, 2=×1, 3=×2, 4=×3 of `WLED_PWM_FREQ`) |

### Art-Net only (type 82 or 83)

| JSON key | Form field | Type | Description |
|----------|------------|------|-------------|
| `artnet_outputs` | `AO{n}` | uint8 | Number of Art-Net outputs (≥1) |
| `artnet_leds_per_output` | `AL{n}` | uint16 | LEDs per output |
| `artnet_fps_limit` | `AF{n}` | uint8 | FPS limit (default 30) |

### Color order values

| Value | Order |
|-------|-------|
| 0 | GRB *(default)* |
| 1 | RGB |
| 2 | BRG |
| 3 | RBG |
| 4 | BGR |
| 5 | GBR |

### White channel swap values (upper nibble of `order`)

| Value | Swap |
|-------|------|
| 0 | None |
| 1 | W & B |
| 2 | W & G |
| 3 | W & R |

### Pin count per bus category

| Category | `pin[]` length | Meaning |
|----------|---------------|---------|
| Digital clockless (16–31) | 1 | Data GPIO |
| Digital SPI (50–54) | 2 | `[data, clock]` GPIO |
| PWM analog (41–45) | 1–5 | One GPIO per channel (`type − 40`) |
| Network virtual (80–95) | 4 | Four octets of destination IP address |
| HUB75 matrix (100–110) | 1 | Chain length (1–6 panels; GPIO pins are hardcoded per board in firmware) |

---

## Macro helpers (from `const.h`)

```c
#define IS_DIGITAL(t)     (((t) & 0x10) || ((t) == TYPE_HUB75MATRIX))  // 16–31 and 48–63, plus HUB75
#define IS_PWM(t)         ((t) > 40 && (t) < 46)
#define NUM_PWM_PINS(t)   ((t) - 40)   // for TYPE_ANALOG_1CH–5CH only
#define IS_2PIN(t)        ((t) > 47)
#define IS_VIRTUAL(t)     ((t) <= TYPE_RESERVED || ((t) >= TYPE_NET_DDP_RGB && (t) < (TYPE_NET_DDP_RGB + 16)))
#define EXCLUDE_FROM_ABL(t) (IS_VIRTUAL(t) || ((t) >= TYPE_HUB75MATRIX && (t) < (TYPE_HUB75MATRIX + 10)))
```

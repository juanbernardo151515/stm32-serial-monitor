# STM32 Serial Monitor Library

Library Arduino-like `Serial.print()` untuk **STM32F446RE Nucleo** via USART2 (ST-Link VCP).

## Fitur

- API mirip Arduino: `Serial_Begin()`, `Serial_Print()`, `Serial_Println()`
- Support `printf()` standar C (sudah retarget ke UART)
- Non-blocking RX via interrupt + ring buffer
- Kompatibel bare-metal dan FreeRTOS
- Zero dependency selain HAL STM32

## Hardware

- **Board**: STM32F446RE Nucleo
- **UART**: USART2 (default ke ST-Link VCP)
- **Pin**: PA2 (TX), PA3 (RX)

## Instalasi Cepat

1. Copy `serial_monitor.h` ke folder `Core/Inc/` project kamu
2. Copy `serial_monitor.c` ke folder `Core/Src/` project kamu
3. Setup USART2 di CubeMX dengan NVIC interrupt enabled
4. Baca panduan lengkap di [SERIAL_MONITOR_GUIDE.md](SERIAL_MONITOR_GUIDE.md)

## Contoh Penggunaan

```c
#include "serial_monitor.h"
#include <string.h>

int main(void) {
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_USART2_UART_Init();

    Serial_Begin(115200);
    Serial_Println("Hello from STM32!");

    while (1) {
        Serial_Println("Uptime: %lu ms", HAL_GetTick());
        HAL_Delay(1000);
    }
}

/* Di USER CODE BEGIN 4 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART2) {
        Serial_RxCallback();
    }
}
```

## Dokumentasi Lengkap

Untuk panduan step-by-step termasuk setup CubeMX, troubleshooting, dan referensi API lengkap, baca file [SERIAL_MONITOR_GUIDE.md](SERIAL_MONITOR_GUIDE.md).

## Struktur Repository

```
stm32-serial-monitor/
├── serial_monitor.h            Header library
├── serial_monitor.c            Implementation
├── SERIAL_MONITOR_GUIDE.md     Panduan lengkap
└── README.md                   File ini
```

## License

MIT License — bebas digunakan untuk project apapun.

## Author

Juan Kamari — [GitHub](https://github.com/juankamari)

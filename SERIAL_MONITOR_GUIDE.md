# Serial Monitor Library — Panduan Penggunaan

Library ini menyediakan API mirip `Serial.print()` Arduino untuk STM32F446RE Nucleo, menggunakan **USART2** yang secara default terhubung ke ST-Link Virtual COM Port (VCP) via USB.

---

## Daftar Isi

1. [Setup di File `.ioc` (CubeMX)](#bagian-1--setup-di-file-ioc-cubemx)
2. [Tambahkan File Library ke Project](#bagian-2--tambahkan-file-library-ke-project)
3. [Edit `main.c`](#bagian-3--edit-mainc)
4. [Build, Flash, dan Lihat Output](#bagian-4--build-flash-dan-lihat-output)
5. [Troubleshooting](#troubleshooting)
6. [Referensi API](#referensi-api)

---

## Bagian 1 — Setup di File `.ioc` (CubeMX)

Buka file `.ioc` project kamu di CubeIDE, lalu lakukan:

### 1.1 Verifikasi USART2 aktif

Di tab **Pinout & Configuration** → kategori **Connectivity** → klik **USART2**. Pastikan:

| Parameter    | Nilai           |
|--------------|-----------------|
| Mode         | Asynchronous    |
| Baud Rate    | 115200          |
| Word Length  | 8 Bits          |
| Parity       | None            |
| Stop Bits    | 1               |

Pin PA2 (TX) dan PA3 (RX) akan otomatis terkonfigurasi sebagai Alternate Function.

### 1.2 Enable interrupt USART2

> ⚠️ **Langkah paling sering terlewat**

Di USART2 → tab **NVIC Settings** → **centang** kotak `USART2 global interrupt`.

### 1.3 Generate code

Tekan **Ctrl+S** → CubeIDE akan menanyakan "Generate code?" → pilih **Yes**.

---

## Bagian 2 — Tambahkan File Library ke Project

### 2.1 Copy file library

Copy dua file berikut ke project kamu:

- `serial_monitor.h` → ke folder **`Core/Inc/`**
- `serial_monitor.c` → ke folder **`Core/Src/`**

> **Tips**: Drag-and-drop dari file explorer ke folder di Project Explorer CubeIDE → pilih **"Copy files"** saat ditanya.

### 2.2 Pastikan konfigurasi bare-metal

Buka `serial_monitor.h`, pastikan baris ini bernilai `0` (sudah default):

```c
#define SERIAL_USE_FREERTOS     0
```

Set ke `1` hanya jika kamu menggunakan FreeRTOS.

---

## Bagian 3 — Edit `main.c`

Buka `Core/Src/main.c`. Cari 4 blok berikut dengan **Ctrl+F**, lalu tambahkan kode sesuai posisi.

### 3.1 Blok `USER CODE BEGIN Includes` — bagian atas file

```c
/* USER CODE BEGIN Includes */
#include "serial_monitor.h"
#include <string.h>
/* USER CODE END Includes */
```

### 3.2 Blok `USER CODE BEGIN 2` — di dalam `main()`, setelah semua `MX_xxx_Init()`

```c
/* USER CODE BEGIN 2 */
Serial_Begin(115200);
Serial_Println("=== Nucleo F446RE ready ===");

uint32_t t_last = 0;
uint32_t counter = 0;
/* USER CODE END 2 */
```

### 3.3 Blok `USER CODE BEGIN 3` — di dalam `while(1)`

```c
/* USER CODE BEGIN 3 */
uint32_t now = HAL_GetTick();

/* Print periodik setiap 1 detik (non-blocking) */
if (now - t_last >= 1000U) {
    t_last = now;
    Serial_Println("Tick %lu", ++counter);
}

/* Handle command dari serial */
if (Serial_Available() > 0) {
    char line[64];
    if (Serial_ReadLine(line, sizeof(line), 50U) > 0) {
        Serial_Println(">> %s", line);
    }
}
```

> **Catatan**: Penutup `USER CODE END 3` sudah ada setelah `while(1)` — jangan duplikasi.

### 3.4 Blok `USER CODE BEGIN 4` — di bagian bawah file, di luar `main()`

```c
/* USER CODE BEGIN 4 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2) {
        Serial_RxCallback();
    }
}
/* USER CODE END 4 */
```

> ⚠️ **Penting**: `USER CODE BEGIN 4` harus berada **di bawah** setelah fungsi `SystemClock_Config`, `MX_GPIO_Init`, dan `MX_USART2_UART_Init`. Jika kamu paste di dalam `main()` atau di dalam `while(1)`, akan muncul error `invalid storage class for function`.

---

## Bagian 4 — Build, Flash, dan Lihat Output

### 4.1 Build

Tekan **Ctrl+B**. Seharusnya sukses tanpa error.

### 4.2 Flash ke Nucleo

Colok USB ke Nucleo, tekan **Ctrl+Alt+F11** (atau klik tombol Run ▶).

### 4.3 Buka Serial Monitor

**Opsi A — CubeIDE Terminal:**
1. Menu: **Window → Show View → Terminal**
2. Klik ikon "Open a Terminal"
3. Terminal type: **Serial Terminal**
4. Port: pilih **STLink Virtual COM Port** (Linux/Mac: `/dev/ttyACM0`)
5. Baud rate: **115200**
6. Klik **OK**

**Opsi B — Aplikasi lain:**
- Arduino IDE → Tools → Serial Monitor
- PuTTY, Tera Term, minicom, atau screen
- Setting: `115200 baud, 8N1, no flow control`

### 4.4 Output yang diharapkan

```
=== Nucleo F446RE ready ===
Tick 1
Tick 2
Tick 3
...
```

Kamu juga bisa ketik pesan di terminal + Enter → Nucleo akan echo balik: `>> pesan_kamu`.

---

## Troubleshooting

| Gejala                                       | Penyebab paling sering                                           |
|----------------------------------------------|------------------------------------------------------------------|
| Error `invalid storage class`                | Callback dipaste di dalam `main()`, harus di blok 4              |
| Error `undefined reference to strcmp`        | Lupa `#include <string.h>` di blok Includes                      |
| Error `undefined reference to Serial_xxx`    | File `serial_monitor.c` belum masuk ke `Core/Src/`               |
| Output tidak muncul di serial monitor        | NVIC interrupt USART2 belum dicentang di `.ioc`                  |
| Output muncul tapi karakter acak             | Baud rate terminal tidak 115200                                  |
| Build sukses tapi RX tidak merespon          | Lupa paste callback `HAL_UART_RxCpltCallback` di blok 4          |
| `printf("%f", x)` tidak menampilkan float    | Enable "Use float with printf" di project properties             |

---

## Referensi API

### Inisialisasi

| Fungsi                              | Deskripsi                                     |
|-------------------------------------|-----------------------------------------------|
| `Serial_Begin(baudrate)`            | Inisialisasi library dengan baud rate tertentu |

### Output (Transmit)

| Fungsi                                 | Deskripsi                                    |
|----------------------------------------|----------------------------------------------|
| `Serial_Print(fmt, ...)`               | Print dengan format printf, tanpa newline    |
| `Serial_Println(fmt, ...)`             | Print dengan format printf + newline `\r\n`  |
| `Serial_Write(byte)`                   | Kirim 1 byte raw                             |
| `Serial_WriteBuffer(data, len)`        | Kirim buffer byte                            |
| `printf(fmt, ...)`                     | Standard C printf (sudah di-retarget ke UART)|

### Input (Receive)

| Fungsi                                        | Deskripsi                              |
|-----------------------------------------------|----------------------------------------|
| `Serial_Available()`                          | Jumlah byte di buffer RX               |
| `Serial_Read()`                               | Baca 1 byte, return -1 jika kosong     |
| `Serial_Peek()`                               | Lihat byte berikutnya tanpa consume    |
| `Serial_ReadLine(buf, max_len, timeout_ms)`   | Baca 1 baris sampai `\n` atau `\r\n`   |
| `Serial_Flush()`                              | Kosongkan buffer RX                    |

### Contoh penggunaan

```c
/* Print nilai sensor */
Serial_Println("Sensor distance: %d cm", distance);

/* Print float (butuh enable "Use float with printf") */
Serial_Println("Voltage: %.3f V", voltage);

/* Baca command dari user */
if (Serial_Available() > 0) {
    char cmd[32];
    if (Serial_ReadLine(cmd, sizeof(cmd), 100U) > 0) {
        if (strcmp(cmd, "start") == 0) {
            /* lakukan sesuatu */
        }
    }
}

/* printf standar juga bekerja */
printf("Hello from STM32!\r\n");
```

---

## Konfigurasi Lanjutan

Semua pengaturan ada di bagian atas `serial_monitor.h`:

```c
#define SERIAL_UART_HANDLE      huart2    /* Ganti ke huart1/huart3 jika perlu */
#define SERIAL_RX_BUFFER_SIZE   256U      /* Harus power of 2 */
#define SERIAL_LINE_MAX_LEN     128U      /* Max panjang 1 baris */
#define SERIAL_PRINTF_BUF_SIZE  256U      /* Max panjang 1 print */
#define SERIAL_TX_TIMEOUT_MS    100U      /* Timeout transmit */
#define SERIAL_USE_FREERTOS     0         /* 1 jika pakai FreeRTOS */
```

---

## Catatan Kompatibilitas

- **Target**: STM32F446RE Nucleo-64 (juga kompatibel dengan board STM32F4 lain)
- **Toolchain**: STM32CubeIDE (GCC ARM)
- **HAL Driver**: STM32F4 HAL
- **Mode**: Bare-metal (default), FreeRTOS (dengan macro flag)

---

*Dibuat untuk project Juan Kamari — STM32 embedded development.*

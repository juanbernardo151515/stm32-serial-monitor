/**
 ******************************************************************************
 * @file    serial_monitor.c
 * @brief   Arduino-like Serial Monitor Library - Implementation
 ******************************************************************************
 */

#include "serial_monitor.h"
#include <stdarg.h>
#include <string.h>

#if SERIAL_USE_FREERTOS
  #include "cmsis_os.h"
  static osMutexId_t serial_tx_mutex;
  static const osMutexAttr_t serial_tx_mutex_attr = {
      "SerialTxMutex", osMutexRecursive, NULL, 0U
  };
  #define SERIAL_LOCK()    osMutexAcquire(serial_tx_mutex, osWaitForever)
  #define SERIAL_UNLOCK()  osMutexRelease(serial_tx_mutex)
#else
  #define SERIAL_LOCK()    ((void)0)
  #define SERIAL_UNLOCK()  ((void)0)
#endif

/* ============================================================================
 * RX RING BUFFER (lock-free single-producer single-consumer)
 * ============================================================================ */

static volatile uint8_t  rx_buffer[SERIAL_RX_BUFFER_SIZE];
static volatile uint16_t rx_head = 0;  /* Written by ISR (producer) */
static volatile uint16_t rx_tail = 0;  /* Written by main (consumer) */

/* Single-byte landing zone for HAL_UART_Receive_IT */
static uint8_t rx_byte;

static bool initialized = false;

/* Compile-time check: buffer size must be power of 2 */
_Static_assert((SERIAL_RX_BUFFER_SIZE & (SERIAL_RX_BUFFER_SIZE - 1)) == 0,
               "SERIAL_RX_BUFFER_SIZE must be a power of 2");

/* ============================================================================
 * INITIALIZATION
 * ============================================================================ */

bool Serial_Begin(uint32_t baudrate)
{
    /* Re-init UART if a new baud rate is requested.
     * This overrides whatever CubeMX set, giving user flexibility. */
    if (baudrate != 0U && SERIAL_UART_HANDLE.Init.BaudRate != baudrate) {
        if (HAL_UART_DeInit(&SERIAL_UART_HANDLE) != HAL_OK) {
            return false;
        }
        SERIAL_UART_HANDLE.Init.BaudRate = baudrate;
        if (HAL_UART_Init(&SERIAL_UART_HANDLE) != HAL_OK) {
            return false;
        }
    }

#if SERIAL_USE_FREERTOS
    serial_tx_mutex = osMutexNew(&serial_tx_mutex_attr);
    if (serial_tx_mutex == NULL) return false;
#endif

    /* Kick off interrupt-driven reception */
    rx_head = 0;
    rx_tail = 0;
    if (HAL_UART_Receive_IT(&SERIAL_UART_HANDLE, &rx_byte, 1) != HAL_OK) {
        return false;
    }

    initialized = true;
    return true;
}

/* ============================================================================
 * TX (blocking)
 * ============================================================================ */

void Serial_Write(uint8_t byte)
{
    HAL_UART_Transmit(&SERIAL_UART_HANDLE, &byte, 1, SERIAL_TX_TIMEOUT_MS);
}

void Serial_WriteBuffer(const uint8_t *data, uint16_t len)
{
    if (data == NULL || len == 0U) return;
    HAL_UART_Transmit(&SERIAL_UART_HANDLE, (uint8_t *)data, len,
                      SERIAL_TX_TIMEOUT_MS);
}

void Serial_Print(const char *fmt, ...)
{
    if (fmt == NULL) return;

    char buf[SERIAL_PRINTF_BUF_SIZE];
    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    if (len <= 0) return;
    if (len >= (int)sizeof(buf)) len = sizeof(buf) - 1;  /* Truncated */

    SERIAL_LOCK();
    HAL_UART_Transmit(&SERIAL_UART_HANDLE, (uint8_t *)buf, (uint16_t)len,
                      SERIAL_TX_TIMEOUT_MS);
    SERIAL_UNLOCK();
}

void Serial_Println(const char *fmt, ...)
{
    if (fmt == NULL) return;

    char buf[SERIAL_PRINTF_BUF_SIZE];
    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    if (len < 0) return;
    if (len >= (int)sizeof(buf) - 2) len = sizeof(buf) - 3;

    /* Append CRLF */
    buf[len++] = '\r';
    buf[len++] = '\n';

    SERIAL_LOCK();
    HAL_UART_Transmit(&SERIAL_UART_HANDLE, (uint8_t *)buf, (uint16_t)len,
                      SERIAL_TX_TIMEOUT_MS);
    SERIAL_UNLOCK();
}

/* ============================================================================
 * RX (non-blocking via ring buffer)
 * ============================================================================ */

uint16_t Serial_Available(void)
{
    /* Circular distance head - tail, wrapped by buffer size */
    return (uint16_t)((rx_head - rx_tail) & (SERIAL_RX_BUFFER_SIZE - 1));
}

int16_t Serial_Read(void)
{
    if (rx_head == rx_tail) return -1;  /* Empty */

    uint8_t b = rx_buffer[rx_tail];
    rx_tail = (rx_tail + 1) & (SERIAL_RX_BUFFER_SIZE - 1);
    return (int16_t)b;
}

int16_t Serial_Peek(void)
{
    if (rx_head == rx_tail) return -1;
    return (int16_t)rx_buffer[rx_tail];
}

void Serial_Flush(void)
{
    rx_tail = rx_head;
}

int16_t Serial_ReadLine(char *out_buf, uint16_t max_len, uint32_t timeout_ms)
{
    if (out_buf == NULL || max_len < 2U) return -1;

    uint16_t idx = 0;
    uint32_t t_start = HAL_GetTick();

    while (idx < (max_len - 1U)) {
        int16_t c = Serial_Read();
        if (c < 0) {
            if (timeout_ms > 0U && (HAL_GetTick() - t_start) >= timeout_ms) {
                out_buf[idx] = '\0';
                return (idx > 0) ? (int16_t)idx : -1;
            }
            continue;
        }

        /* Handle line terminators */
        if (c == '\r') {
            /* Wait briefly to check for following '\n' and consume it */
            uint32_t wait_start = HAL_GetTick();
            while ((HAL_GetTick() - wait_start) < 5U) {
                if (Serial_Peek() == '\n') { Serial_Read(); break; }
            }
            break;
        }
        if (c == '\n') break;

        out_buf[idx++] = (char)c;
    }

    out_buf[idx] = '\0';
    return (int16_t)idx;
}

/* ============================================================================
 * ISR HOOK
 * ============================================================================ */

void Serial_RxCallback(void)
{
    /* Store received byte into ring buffer. Drop if full (overwrite policy
     * would corrupt consumer's view; drop is safer for a debug monitor). */
    uint16_t next_head = (rx_head + 1) & (SERIAL_RX_BUFFER_SIZE - 1);
    if (next_head != rx_tail) {
        rx_buffer[rx_head] = rx_byte;
        rx_head = next_head;
    }
    /* Restart reception for next byte */
    HAL_UART_Receive_IT(&SERIAL_UART_HANDLE, &rx_byte, 1);
}

/* ============================================================================
 * STDIO RETARGET (for printf, puts, etc.)
 * ============================================================================
 * This lets you use standard C printf() in addition to Serial_Print().
 * With newlib/newlib-nano (GCC ARM default in CubeIDE), overriding _write
 * is the standard way to retarget stdio.
 *
 * If you use Keil or IAR, the hook function is different (fputc for Keil,
 * __write for IAR). For GCC/CubeIDE (your setup), _write is correct.
 * ============================================================================ */

int _write(int file, char *ptr, int len)
{
    (void)file;
    if (ptr == NULL || len <= 0) return 0;

    SERIAL_LOCK();
    HAL_UART_Transmit(&SERIAL_UART_HANDLE, (uint8_t *)ptr, (uint16_t)len,
                      SERIAL_TX_TIMEOUT_MS);
    SERIAL_UNLOCK();
    return len;
}

/* Optional: retarget _read too, so scanf() works (blocking).
 * Most debug use cases don't need this, but included for completeness. */
int _read(int file, char *ptr, int len)
{
    (void)file;
    if (ptr == NULL || len <= 0) return 0;

    int count = 0;
    while (count < len) {
        int16_t c = Serial_Read();
        if (c < 0) {
            /* Block until at least one byte available */
            if (count == 0) continue;
            break;
        }
        ptr[count++] = (char)c;
        if (c == '\n') break;
    }
    return count;
}

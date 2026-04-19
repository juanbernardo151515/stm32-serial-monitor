/**
 ******************************************************************************
 * @file    serial_monitor.h
 * @brief   Arduino-like Serial Monitor Library for STM32F446RE Nucleo
 * @author  Juan Kamari
 *
 * Default target: USART2 (ST-Link VCP on Nucleo F446RE)
 *   - TX: PA2 (Alternate Function 7)
 *   - RX: PA3 (Alternate Function 7)
 *   - Baud: user-selectable via Serial_Begin()
 *
 * Features:
 *  - Arduino-like API: Serial_Begin, Serial_Print, Serial_Println,
 *    Serial_Available, Serial_Read, Serial_ReadLine
 *  - Full printf() support via stdio retarget (so printf works too)
 *  - Non-blocking RX using interrupt + ring buffer
 *  - Blocking TX (simple and reliable for debug output)
 *  - Optional FreeRTOS mutex for thread safety
 *
 * CubeMX setup required:
 *  - USART2: Asynchronous mode
 *  - Baud rate: any (library will re-init to requested rate)
 *  - Word length: 8 bits, Stop bits: 1, Parity: None
 *  - NVIC: enable USART2 global interrupt
 *  - No DMA needed for basic usage
 ******************************************************************************
 */

#ifndef SERIAL_MONITOR_H
#define SERIAL_MONITOR_H

#include "stm32f4xx_hal.h"
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

/* ============================================================================
 * CONFIGURATION
 * ============================================================================ */

/* Which UART peripheral to use. Change to &huart1/&huart3 if needed.
 * For Nucleo F446RE VCP, use USART2 (the default). */
#define SERIAL_UART_HANDLE      huart2
#define SERIAL_UART_INSTANCE    USART2

/* Ring buffer size for RX. Must be power of 2 for fast modulo. */
#define SERIAL_RX_BUFFER_SIZE   256U

/* Max line length for Serial_ReadLine() */
#define SERIAL_LINE_MAX_LEN     128U

/* Printf buffer size (stack-allocated per call) */
#define SERIAL_PRINTF_BUF_SIZE  256U

/* TX timeout in ms for HAL_UART_Transmit */
#define SERIAL_TX_TIMEOUT_MS    100U

/* Set to 1 if using FreeRTOS and want thread-safe prints.
 * Set to 0 for bare-metal or single-task use. */
#define SERIAL_USE_FREERTOS     0

/* ============================================================================
 * EXTERNAL HANDLE (defined in main.c by CubeMX)
 * ============================================================================ */
extern UART_HandleTypeDef SERIAL_UART_HANDLE;

/* ============================================================================
 * PUBLIC API
 * ============================================================================ */

/**
 * @brief  Initialize serial library. Call after MX_USART2_UART_Init().
 * @param  baudrate  Desired baud rate (e.g., 9600, 115200, 230400).
 *                   Pass 0 to keep CubeMX-configured baud.
 * @retval true on success, false on failure
 */
bool Serial_Begin(uint32_t baudrate);

/**
 * @brief  Arduino-style print with printf formatting.
 *         Example: Serial_Print("Sensor: %d cm\n", distance);
 */
void Serial_Print(const char *fmt, ...);

/**
 * @brief  Like Serial_Print but appends "\r\n" automatically.
 */
void Serial_Println(const char *fmt, ...);

/**
 * @brief  Write a single raw byte.
 */
void Serial_Write(uint8_t byte);

/**
 * @brief  Write raw buffer of given length.
 */
void Serial_WriteBuffer(const uint8_t *data, uint16_t len);

/**
 * @brief  Number of bytes available in RX ring buffer.
 */
uint16_t Serial_Available(void);

/**
 * @brief  Read one byte from RX buffer.
 * @retval Byte value (0-255), or -1 if buffer is empty
 */
int16_t Serial_Read(void);

/**
 * @brief  Peek next byte without removing from buffer.
 * @retval Byte value (0-255), or -1 if buffer is empty
 */
int16_t Serial_Peek(void);

/**
 * @brief  Blocking read of one line (terminated by '\n' or '\r\n').
 *         The terminator is consumed but not written to output buffer.
 * @param  out_buf  Destination buffer
 * @param  max_len  Size of destination buffer (line will be null-terminated)
 * @param  timeout_ms  Maximum wait time. Pass 0 for no timeout (wait forever).
 * @retval Number of characters read (excluding null terminator),
 *         or -1 on timeout.
 */
int16_t Serial_ReadLine(char *out_buf, uint16_t max_len, uint32_t timeout_ms);

/**
 * @brief  Clear RX buffer.
 */
void Serial_Flush(void);

/**
 * @brief  ISR hook. Call this from HAL_UART_RxCpltCallback in main.c:
 *           void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
 *               if (huart->Instance == USART2) Serial_RxCallback();
 *           }
 */
void Serial_RxCallback(void);

#endif /* SERIAL_MONITOR_H */

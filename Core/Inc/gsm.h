#ifndef __GSM_H
#define __GSM_H
#include <stdio.h>    // для snprintf, sscanf
#include <string.h>   // для memcpy, strncpy, strstr
#include <stdint.h>   // для uint8_t, uint16_t и т.д.
#include <stdbool.h>  // для bool, true, false
#include "stm32l4xx_hal.h"

#define GSM_RX_BUFFER_SIZE 1024
#define USR_RX_BUFFER_SIZE 1024


#define RX_BUFFER_SIZE 128
extern uint8_t rxBuf[RX_BUFFER_SIZE];
extern uint8_t usrrxBuf[RX_BUFFER_SIZE];

extern uint8_t gsm_rx_buffer[GSM_RX_BUFFER_SIZE];
extern uint8_t usr_rx_buffer[GSM_RX_BUFFER_SIZE];

void process_gsm_data(uint8_t *data, uint16_t len);
void gsm_init(void);
void gsm_send_command(const char* cmd);
bool gsm_wait_response(const char* expected_response, uint32_t timeout_ms);
void gsm_uart_idle_callback(void);
void gsm_unlock_sim(const char *pin);
void gsm_call_number(const char *number);
uint8_t gsm_get_signal_quality(uint8_t* rssi_out, uint8_t* ber_out);
uint8_t gsm_scan_operators(char* output_buffer, uint32_t output_size);
extern volatile uint16_t gsm_received_length;
extern volatile uint16_t usr_received_length;
#endif /* __GSM_H */

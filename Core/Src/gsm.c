#include "gsm.h"
#include "usart.h"  // Для доступа к huart2

extern UART_HandleTypeDef huart2;  // huart2 определён в usart.c
extern UART_HandleTypeDef huart1;

uint8_t gsm_rx_buffer[GSM_RX_BUFFER_SIZE] = { 0 };  // Буфер для приёма данных
uint8_t usr_rx_buffer[USR_RX_BUFFER_SIZE] = { 0 };

uint8_t rxBuf[RX_BUFFER_SIZE];
uint8_t usrrxBuf[RX_BUFFER_SIZE];

volatile uint16_t gsm_received_length = 0;
volatile uint16_t usr_received_length = 0;

void gsm_init(void) {
	HAL_UARTEx_ReceiveToIdle_DMA(&huart2, rxBuf, RX_BUFFER_SIZE);
	__HAL_DMA_DISABLE_IT(huart2.hdmarx, DMA_IT_HT); // отключаем половинный коллбек, чтобы не мешал
	HAL_UARTEx_ReceiveToIdle_DMA(&huart1, usrrxBuf, RX_BUFFER_SIZE);
		__HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT); // отключаем половинный коллбек, чтобы не мешал
}

void gsm_send_command(const char *cmd) {
    memset(gsm_rx_buffer, 0, GSM_RX_BUFFER_SIZE);   // Очистить буфер
    gsm_received_length = 0;                        // Сброс длины приёма
    HAL_UART_Transmit(&huart2, (uint8_t*) cmd, strlen(cmd), HAL_MAX_DELAY);
    __HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE);   // Включаем IDLE

}

void process_gsm_data(uint8_t *data, uint16_t len)
{
    // Для отладки выведем, что приняли
    char dbg[128];
    snprintf(dbg, sizeof(dbg), "GSM RX (%d): %.*s\r\n", len, len, data);
    HAL_UART_Transmit(&huart2, (uint8_t*)dbg, strlen(dbg), HAL_MAX_DELAY);

    // Тут можно потом сделать парсинг "OK", "ERROR" и т.д.
}

bool gsm_wait_response(const char *expected_response, uint32_t timeout_ms){

	uint32_t start_tick = HAL_GetTick();

	while ((HAL_GetTick() - start_tick) < timeout_ms) {
		if (gsm_received_length > 0) {
			if (strstr((char*) gsm_rx_buffer, expected_response) != NULL) {
				return 1;
			}
		}
	}
	return 0;
}

void gsm_uart_idle_callback(void) {
	HAL_UART_DMAStop(&huart2); // Остановить DMA
	gsm_received_length = GSM_RX_BUFFER_SIZE
			- __HAL_DMA_GET_COUNTER(huart2.hdmarx); // Узнать, сколько байт принято
	HAL_UART_Receive_DMA(&huart2, gsm_rx_buffer, GSM_RX_BUFFER_SIZE); // Перезапустить приём
}

void gsm_unlock_sim(const char *pin_code) {
	gsm_send_command("AT+CPIN?\r\n");
	if (gsm_wait_response("READY", 3000)) {
		// SIM уже разблокирована
		return;
	} else if (gsm_wait_response("SIM PIN", 3000)) {
		// Нужно ввести PIN
		char cmd[32];
		snprintf(cmd, sizeof(cmd), "AT+CPIN=\"%s\"\r\n", pin_code);
		gsm_send_command(cmd);

		if (gsm_wait_response("OK", 5000)) {
			// PIN принят успешно
		} else {
			// Ошибка при вводе PIN
		}
	} else {
		// SIM недоступна или другая ошибка
	}
}

void gsm_call_number(const char *number) {
	char cmd[32];
	snprintf(cmd, sizeof(cmd), "ATD%s;\r\n", number);
	gsm_send_command(cmd);

	if (gsm_wait_response("OK", 5000)) {
		// Модем принял команду на звонок
	} else {
		// Ошибка вызова
	}
}

uint8_t gsm_get_signal_quality(uint8_t *rssi_out, uint8_t *ber_out) {
	gsm_send_command("AT+CSQ\r\n");

	uint32_t start_tick = HAL_GetTick();
	while ((HAL_GetTick() - start_tick) < 3000) {
		if (gsm_received_length > 0) {
			gsm_rx_buffer[gsm_received_length] = '\0'; // безопасность

			char *p = strstr((char*) gsm_rx_buffer, "+CSQ:");
			if (p) {
				uint8_t rssi = 0, ber = 0;
				if (sscanf(p + 6, "%hhu,%hhu", &rssi, &ber) == 2) {
					*rssi_out = (rssi > 31) ? 31 : rssi;
					*ber_out = ber;
					return 1;
				}
			}
		}
	}

	return 0;
}

uint8_t gsm_scan_operators(char *output_buffer, uint32_t output_size) {
	gsm_send_command("AT+COPS=?\r\n");

	if (gsm_wait_response("OK", 15000)) // сканирование долгое!
			{
		strncpy(output_buffer, (char*) gsm_rx_buffer, output_size - 1);
		output_buffer[output_size - 1] = '\0'; // на всякий случай
		return 1;
	}
	return 0;
}

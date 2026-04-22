/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2025 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "dma.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "gsm.h"
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum {
    LED_OFF = 0,
    LED_AUX_NET,
    LED_DIAL_START,
    LED_DIAL_ACTIVE,
    LED_DIAL_FAIL
} led_mode_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
volatile led_mode_t aux_mode = LED_OFF;
volatile led_mode_t dial_mode = LED_OFF;

uint32_t aux_timer = 0;
uint32_t dial_timer = 0;
uint8_t dial_step = 0;

volatile uint8_t rx_byte = 0;
uint8_t rssi = 0;   // уровень сигнала
uint8_t ber = 0;    // битовая ошибка
volatile bool gsm_response_ready = false;
volatile bool usr_response_ready = false;
char operators_info[GSM_RX_BUFFER_SIZE];  // буфер для операторов
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) {
	if (huart->Instance == USART2) {
		// Очистка флагов ошибок: чтение RDR, если там есть данные
		if (__HAL_UART_GET_FLAG(huart, UART_FLAG_RXNE)) {
			uint8_t dummy = (uint8_t) huart->Instance->RDR;
			(void) dummy;
		}
		// Индикация на светодиоде при ошибке
		//HAL_GPIO_TogglePin(LED2_GPIO_Port, LED2_Pin);
	}
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size) {
	if (huart->Instance == USART2) {
		memcpy((void*) gsm_rx_buffer, rxBuf, Size);
		gsm_rx_buffer[Size] = '\0';
		gsm_received_length = Size;
		gsm_response_ready = true;
		HAL_UART_Transmit(&huart1, gsm_rx_buffer, gsm_received_length, HAL_MAX_DELAY);

		if (strstr(gsm_rx_buffer, "CREG: 0,1") || strstr(gsm_rx_buffer, "CREG: 0,5")) {
		        aux_mode = LED_AUX_NET;
		        aux_timer = HAL_GetTick();
		    }
		if (strstr(gsm_rx_buffer, "CREG: 0,0")) {
				        aux_mode = LED_OFF;
				        aux_timer = HAL_GetTick();
	    }

		    // === СОЕДИНЕНИЕ ===
		    if (strstr(gsm_rx_buffer, "CONNECT")) {
		        dial_mode = LED_DIAL_ACTIVE;
		        dial_timer = HAL_GetTick();
		    }

		    // === ОТКЛОНЕНИЕ ===
		    if (strstr(gsm_rx_buffer, "NO CARRIER") ||
		    	strstr(gsm_rx_buffer, "CME ERROR") ||
		        strstr(gsm_rx_buffer, "BUSY") ||
		        strstr(gsm_rx_buffer, "NO ANSWER")) {

		        dial_mode = LED_DIAL_FAIL;
		        dial_timer = HAL_GetTick();
		    }

		HAL_UARTEx_ReceiveToIdle_DMA(&huart2, rxBuf, sizeof(rxBuf));
		__HAL_DMA_DISABLE_IT(huart->hdmarx, DMA_IT_HT);
	}
	if (huart->Instance == USART1) {
		memcpy((void*) usr_rx_buffer, usrrxBuf, Size);
		usr_rx_buffer[Size] = '\0';
		usr_received_length = Size;
		usr_response_ready = true;
		HAL_UART_Transmit(&huart2, usr_rx_buffer, usr_received_length, HAL_MAX_DELAY);

		// === НАЧАЛО ЗВОНКА ===
		    if (strstr(usr_rx_buffer, "ATD")) {
		        dial_mode = LED_DIAL_START;
		        dial_timer = HAL_GetTick();
		        dial_step = 0;
		    }

		HAL_UARTEx_ReceiveToIdle_DMA(&huart1, usrrxBuf, sizeof(usrrxBuf));
		__HAL_DMA_DISABLE_IT(huart->hdmarx, DMA_IT_HT);
	}
}

void led_update(void)
{
    uint32_t now = HAL_GetTick();

    // === AUX === (1 вспышка в секунду)
    if (aux_mode == LED_AUX_NET) {
        if (now - aux_timer >= 2000) {
            aux_timer = now;
            HAL_GPIO_WritePin(LED13_GPIO_Port, LED13_Pin, GPIO_PIN_RESET);
        }
        if (now - aux_timer >= 50) {
            HAL_GPIO_WritePin(LED13_GPIO_Port, LED13_Pin, GPIO_PIN_SET);
        }
    }

    // === DIAL ===
    switch (dial_mode)
    {
        // 3 короткие вспышки
        case LED_DIAL_START:
            if (now - dial_timer >= 200) {
                dial_timer = now;
                HAL_GPIO_TogglePin(LED11_GPIO_Port, LED11_Pin);
                dial_step++;

                if (dial_step >= 6) {
                    dial_mode = LED_OFF;
                    dial_step = 0;
                    HAL_GPIO_WritePin(LED11_GPIO_Port, LED11_Pin, GPIO_PIN_SET);
                }
            }
            break;

        // 3 сек / 3 сек
        case LED_DIAL_ACTIVE:
            if (now - dial_timer >= 3000) {
                dial_timer = now;
                HAL_GPIO_TogglePin(LED11_GPIO_Port, LED11_Pin);
            }
            break;

        // 0.5 сек включение
        case LED_DIAL_FAIL:
            HAL_GPIO_WritePin(LED13_GPIO_Port, LED12_Pin, GPIO_PIN_RESET);
            if (now - dial_timer >= 500) {
                HAL_GPIO_WritePin(LED13_GPIO_Port, LED12_Pin, GPIO_PIN_SET);
                dial_mode = LED_OFF;
            }
            break;

        default:
            break;
    }
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void) {
	/* USER CODE BEGIN 1 */

	/* USER CODE END 1 */

	/* MCU Configuration--------------------------------------------------------*/

	HAL_Init();

	/* USER CODE BEGIN Init */

	/* USER CODE END Init */

	SystemClock_Config();

	/* USER CODE BEGIN SysInit */

	/* USER CODE END SysInit */

	MX_GPIO_Init();
	MX_DMA_Init();
	MX_USART1_UART_Init();
	MX_USART2_UART_Init();

	/* USER CODE BEGIN 2 */
	HAL_GPIO_WritePin(EN_GPIO_Port, EN_Pin, GPIO_PIN_SET); // Включение DC-DC

	HAL_GPIO_TogglePin(LED11_GPIO_Port, LED11_Pin); //Dialing
	HAL_GPIO_TogglePin(LED12_GPIO_Port, LED12_Pin); //Rejected
	HAL_GPIO_TogglePin(LED13_GPIO_Port, LED13_Pin); //AUX

	HAL_GPIO_WritePin(EN_GPIO_Port, EN_Pin, GPIO_PIN_SET); // Включение DC-DC


	// Падающий уровень на PWRKEY
	HAL_GPIO_WritePin(GSM_ON_GPIO_Port, GSM_ON_Pin, GPIO_PIN_RESET);
	HAL_Delay(100);
	HAL_GPIO_WritePin(GSM_ON_GPIO_Port, GSM_ON_Pin, GPIO_PIN_SET);

	gsm_init();      // Инициализация GSM (DMA + IDLE)
	HAL_Delay(1000);

	while (1)
	{
	    led_update();
	}
	// === 1. Ожидание *ATREADY:1 ===
	uint32_t start_tick = HAL_GetTick();
	bool ok_received = false;

	while(HAL_GetTick() - start_tick < 10000) {
	    if(gsm_response_ready) {
	        gsm_response_ready = false;
	        if(strstr((char*)gsm_rx_buffer, "\r\n*ATREADY: 1\r\n")) {
	            ok_received = true;
	            break;
	        }
	    }
	}

	if(ok_received) HAL_GPIO_WritePin(LED11_GPIO_Port, LED11_Pin, GPIO_PIN_RESET);
	else HAL_GPIO_WritePin(LED13_GPIO_Port, LED13_Pin, GPIO_PIN_RESET);

	HAL_Delay(500);

	// === 2. Проверка AT ===
	gsm_send_command("AT\r\n");
	start_tick = HAL_GetTick();
	ok_received = false;

	while(HAL_GetTick() - start_tick < 3000) {
	    if(gsm_response_ready) {
	        gsm_response_ready = false;
	        if(strstr((char*)gsm_rx_buffer, "OK")) {
	            ok_received = true;
	            break;
	        }
	    }
	}

	if(ok_received) HAL_GPIO_WritePin(LED12_GPIO_Port, LED12_Pin, GPIO_PIN_RESET);
	else HAL_GPIO_WritePin(LED13_GPIO_Port, LED13_Pin, GPIO_PIN_RESET);

	// === 3. Разблокировка SIM ===
	gsm_unlock_sim("0519");

	// === 4. Регистрация в сети ===
	gsm_send_command("AT+CREG?\r\n");
	start_tick = HAL_GetTick();
	bool reg_ok = false;

	while(HAL_GetTick() - start_tick < 1000) {
	    if(gsm_response_ready) {
	        gsm_response_ready = false;
	        if(strstr((char*)gsm_rx_buffer, "+CREG: 0,1") || strstr((char*)gsm_rx_buffer, "+CREG: 0,5")) {
	            reg_ok = true;
	            break;
	        }
	    }
	}

	if(!reg_ok) {
	    HAL_GPIO_WritePin(LED12_GPIO_Port, LED12_Pin, GPIO_PIN_RESET);
	   // while(1);
	}
	//gsm_send_command("AT+SIMEI?\r\n");


	// SMS
	// 7. Отправка SMS "test"
	/*const char sms_number[] = "+79686772293";  // номер получателя
	gsm_send_command("AT+CMGF=1\r\n");        // текстовый режим
	start_tick = HAL_GetTick();
	ok_received = false;
	while(HAL_GetTick() - start_tick < 3000) {
	    if(gsm_response_ready) {
	        gsm_response_ready = false;
	        if(strstr((char*)gsm_rx_buffer, "OK")) {
	            ok_received = true;
	            break;
	        }
	    }
	}

	if(ok_received) {
	    // Формируем команду для отправки SMS
	    char cmd[64];
	    snprintf(cmd, sizeof(cmd), "AT+CMGS=\"%s\"\r\n", sms_number);
	    gsm_send_command(cmd);

	    // ждём приглашение "> "
	    start_tick = HAL_GetTick();
	    ok_received = false;
	    while(HAL_GetTick() - start_tick < 5000) {
	        if(gsm_response_ready) {
	            gsm_response_ready = false;
	            if(strstr((char*)gsm_rx_buffer, ">")) {
	                ok_received = true;
	                break;
	            }
	        }
	    }

	    if(ok_received) {
	        gsm_send_command("test\x1A"); // текст и CTRL+Z
	        start_tick = HAL_GetTick();
	        ok_received = false;
	        while(HAL_GetTick() - start_tick < 10000) {
	            if(gsm_response_ready) {
	                gsm_response_ready = false;
	                if(strstr((char*)gsm_rx_buffer, "OK")) {
	                    ok_received = true;
	                    break;
	                }
	            }
	        }

	        if(ok_received) {
	            HAL_GPIO_WritePin(LED12_GPIO_Port, LED12_Pin, GPIO_PIN_RESET); // SMS отправлена
	        } else {
	            HAL_GPIO_WritePin(LED13_GPIO_Port, LED13_Pin, GPIO_PIN_RESET); // ошибка
	        }
	    } else {
	        HAL_GPIO_WritePin(LED13_GPIO_Port, LED13_Pin, GPIO_PIN_RESET); // не получили приглашение "> "
	    }
	} else {
	    HAL_GPIO_WritePin(LED13_GPIO_Port, LED13_Pin, GPIO_PIN_RESET); // не удалось переключить режим SMS
	}*/
	// === 5. Звонок ===
	const char phone_number[] = "+79686772293";
	char cmd[64];
	snprintf(cmd, sizeof(cmd), "ATD+79686772293;\r\n", phone_number);
	gsm_send_command(cmd);
	HAL_GPIO_WritePin(LED13_GPIO_Port, LED13_Pin, GPIO_PIN_RESET);

	// === 6. Основной цикл ===
	while(1) {
	    // Можно опрашивать GSM каждые X секунд через gsm_send_command
		HAL_GPIO_TogglePin(LED13_GPIO_Port, LED13_Pin);
		HAL_Delay(100);
		HAL_UART_Transmit(&huart1, "hi", 2, HAL_MAX_DELAY);
	}
	/* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_MSI;
  RCC_OscInitStruct.MSIState = RCC_MSI_ON;
  RCC_OscInitStruct.MSICalibrationValue = 0;
  RCC_OscInitStruct.MSIClockRange = RCC_MSIRANGE_6;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_MSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

/*
 * main.c
 *
 *  Created on: Jul 16, 2025
 *      Author: dobao
 */
#include <string.h>
#include <stdbool.h>

#include "stm32PeripheralAddr.h"
#include "rcc.h"
#include "timer.h"
#include "exti.h"
#include "led.h"
#include "uart.h"
#include "dma.h"
#include "adc.h"
#include "flash.h"

/* ------------------------------------------------------------------------------------ */
char rxBuf[1868];
volatile bool updateFirmware = false;
void DMA2_Stream2_IRQHandler(void){
	/* Clear all the flags */
	writeDMA2(21, DMA_LIFCR, SET); //Clear transfer completed interrupt flag of stream 2
	updateFirmware = true;
}



/*------------------------------------------------------------ */
static volatile bool rxIndicator = false;
char rxMessage[25];
int idx = 0;
void USART1_IRQHandler(void){
	if((readUART(5, my_UART1, UART_SR) & 1) == 1){
		rxIndicator = true;
	}

	/*
	 * @note	my_UART_Receive clears interrupt itself because:
	 * 				In this function, it reads SR then DR
	 */
	rxMessage[idx++] = my_UART_Receive(my_UART1);

	if(strstr(rxMessage, "\n")){
		if(strstr(rxMessage, "led on")){
			ledControl(LED_ORANGE, ON);
			uartPrintLog(my_UART1, "--> LED ON\n");
		}
		else if(strstr(rxMessage, "led off")){
			ledControl(LED_ORANGE, OFF);
			uartPrintLog(my_UART1, "--> LED OFF\n");
		}
		else if(strstr(rxMessage, "Thay Nhan dep trai")){
			writeUART(5, my_UART1, UART_CR1, RESET); //Clear RXNEIE
			UART1_DMA_Receiver_Init(rxBuf, sizeof rxBuf);
			uartPrintLog(my_UART1, "--> UPDATING FIRMWARE");
		}
		else{
			uartPrintLog(my_UART1, "--> COMMAND NOT FOUND\n");
		}
		memset(rxMessage, 0, sizeof rxMessage);
		idx = 0;
	}
}



/* ------------------------------------------------------------------------------------ */
static void uartPrintTemperature(UART_Name_t uartName, float temperatureVal, uint8_t decimals){

	uartPrintLog(uartName, "\n");
	uartPrintLog(uartName, "Board Temperature: ");
	uartPrintFloat(uartName, temperatureVal, decimals);
	uartPrintLog(uartName, "*C");

}



/* ------------------------------------------------------------------------------------ */
float temperatureVal = 0;
int main(void){
	RCC_init();
	initTimer(my_TIM1); //100MHz, 1 tick per 0.001s

	ledBlueInit();
	ledOrangeInit();
	ledRedInit();
	ledGreenInit();

	UART_Init(my_GPIO_PIN_6,
			  my_GPIO_PIN_7,
			  my_GPIOB,
			  my_UART1,
			  9600,
			  PARITY_ODD,
			  _9B_WORDLENGTH);
	ADC_temperatureSensorInit();

	while(1){
		if(updateFirmware == true){

			writeDMA2(0, DMA_S2CR, RESET); //Disable DMA2 Stream 2
			while((readDMA2(0, DMA_S2CR) & 1) == 1); //Wait for DMA2 Stream 2 is truly turned off
			__asm("cpsid i");
			firmwareUpdate(rxBuf, sizeof rxBuf);
		}

		delay(500);
		temperatureVal = temperatureSensorRead();
		uartPrintTemperature(my_UART1, temperatureVal, 2);
	}
}

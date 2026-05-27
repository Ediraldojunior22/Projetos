/**
  ******************************************************************************
  * @file    stm32h7xx_it.c
  * @brief   Interrupt Service Routines
  ******************************************************************************
  */

#include "stm32h7xx_it.h"
#include "stm32h7xx.h"
#include <stdint.h>

/* ============================================================================
 * Variaveis exigidas pelo enunciado
 * ============================================================================ */

volatile uint16_t pot_valor = 0U;
volatile uint8_t dir_motor = 0U;
volatile uint8_t flag = 0U;

/* ============================================================================
 * Rotinas auxiliares de passagem de dados entre main.c e stm32h7xx_it.c
 * ============================================================================ */

uint16_t Read_Data(void)
{
    flag = 0U;
    return pot_valor;
}

uint8_t ADC_Complete(void)
{
    return flag;
}

/* ============================================================================
 * ADC_IRQHandler
 *
 * Fim de conversao do ADC:
 * - le ADC1->DR;
 * - atualiza pot_valor;
 * - seta flag = 1.
 * ============================================================================ */

void ADC_IRQHandler(void)
{
    if ((ADC1->ISR & ADC_ISR_EOC) != 0U)
    {
        /*
         * Le os 10 bits validos da conversao.
         */
        pot_valor = (uint16_t)(ADC1->DR & 0x03FFU);

        flag = 1U;
    }

    /*
     * Limpa eventual flag de overrun.
     */
    if ((ADC1->ISR & ADC_ISR_OVR) != 0U)
    {
        ADC1->ISR |= ADC_ISR_OVR;
    }
}

/* ============================================================================
 * EXTI15_10_IRQHandler
 *
 * Interrupcao do botao azul em PC13:
 * - detecta borda de subida;
 * - alterna dir_motor.
 * ============================================================================ */

void EXTI15_10_IRQHandler(void)
{
    if ((EXTI->PR1 & EXTI_PR1_PR13) != 0U)
    {
        /*
         * Limpa pendencia da interrupcao.
         */
        EXTI->PR1 = EXTI_PR1_PR13;

        /*
         * Alterna direcao do motor.
         */
        dir_motor ^= 1U;
    }
}

/* ============================================================================
 * Handlers padrao
 * ============================================================================ */

void NMI_Handler(void)
{
    while (1)
    {
    }
}

void HardFault_Handler(void)
{
    while (1)
    {
    }
}

void MemManage_Handler(void)
{
    while (1)
    {
    }
}

void BusFault_Handler(void)
{
    while (1)
    {
    }
}

void UsageFault_Handler(void)
{
    while (1)
    {
    }
}

void SVC_Handler(void)
{
}

void DebugMon_Handler(void)
{
}

void PendSV_Handler(void)
{
}

void SysTick_Handler(void)
{
}

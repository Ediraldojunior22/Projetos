/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Controle de motor DC por potenciometro com feedback em LED
  ******************************************************************************
  */

#include "stm32h7xx.h"
#include <stdint.h>

/* ============================================================================
 * Constantes gerais
 * ============================================================================ */

#define ADC_MAX_10_BITS             1023U
#define PWM_MAX_DUTY                100U

/*
 * Zona de parada.
 * Se o potenciometro estiver muito proximo do minimo, o motor para e o LED apaga.
 */
#define ADC_STOP_MARGIN             8U

/*
 * Calibracao dinamica da faixa do potenciometro.
 * Se a diferenca entre menor e maior leitura vista for maior que este valor,
 * o firmware passa a mapear essa faixa real para 0..100%.
 */
#define ADC_DYNAMIC_MIN_SPAN        60U

/*
 * Duty minimo efetivo do motor.
 *
 * Motores DC pequenos, principalmente passando por ponte H L293D/L298,
 * muitas vezes nao respondem bem com PWM muito baixo.
 *
 * Com esta configuracao:
 * - potenciometro no minimo -> motor parado;
 * - saiu do minimo -> PWM ja entra em uma faixa mais perceptivel;
 * - potenciometro no maximo -> PWM chega a 100%.
 */
#define MOTOR_MIN_EFFECTIVE_DUTY    22U

/*
 * LED azul ativo alto.
 * Voce testou que ACTIVE_LOW = 1 deixava invertido.
 */
#define LED_BLUE_ACTIVE_LOW         0U

/*
 * Frequencias:
 *
 * Motor:
 * f_PWM = 64 MHz / ((1279 + 1) * (99 + 1)) = 500 Hz
 *
 * LED:
 * f_PWM = 64 MHz / ((12799 + 1) * (99 + 1)) = 50 Hz
 *
 * TIM6:
 * base = 64 MHz / (6399 + 1) = 10 kHz
 * trigger = 10 kHz / (99 + 1) = 100 Hz
 */
#define TIM3_PSC_MOTOR              1279U
#define TIM4_PSC_LED                12799U
#define TIM6_PSC_BASE_10KHZ         6399U
#define ARR_100_NIVEIS              99U
#define TIM6_ARR_100HZ              99U

/* ============================================================================
 * Variaveis vindas do arquivo stm32h7xx_it.c
 * ============================================================================ */

extern volatile uint8_t dir_motor;

/* ============================================================================
 * Variaveis de debug
 *
 * Voce pode observar estas variaveis no debug para conferir:
 * - dbg_adc_raw: leitura atual do potenciometro.
 * - dbg_adc_min: menor valor lido desde que o firmware iniciou.
 * - dbg_adc_max: maior valor lido desde que o firmware iniciou.
 * - dbg_duty_motor: duty enviado ao motor.
 * - dbg_duty_led: duty enviado ao LED.
 * ============================================================================ */

volatile uint16_t dbg_adc_raw = 0U;
volatile uint16_t dbg_adc_min = 0U;
volatile uint16_t dbg_adc_max = 0U;
volatile uint8_t dbg_duty_motor = 0U;
volatile uint8_t dbg_duty_led = 0U;

/* ============================================================================
 * Prototipos
 * ============================================================================ */

void SystemClock_Config(void);

static void GPIO_Config(void);
static void TIM3_PWM_Motor_Config(void);
static void TIM4_PWM_LED_Config(void);
static void TIM6_TRGO_Config(void);
static void ADC1_Config(void);
static void EXTI_PC13_Config(void);
static void NVIC_Config(void);

static void Start_Conv(void);
static uint8_t ADC_To_Duty(uint16_t adc_value);
static void Atualiza_Motor(uint8_t duty);
static void Atualiza_LED(uint8_t duty);
static void Atualiza_Saidas(uint8_t duty);

/* Funcoes implementadas em stm32h7xx_it.c */
uint16_t Read_Data(void);
uint8_t ADC_Complete(void);

/* ============================================================================
 * main
 * ============================================================================ */

int main(void)
{
    uint16_t data;
    uint8_t duty;

    SystemClock_Config();

    GPIO_Config();
    TIM3_PWM_Motor_Config();
    TIM4_PWM_LED_Config();
    TIM6_TRGO_Config();
    ADC1_Config();
    EXTI_PC13_Config();
    NVIC_Config();

    /*
     * Estado inicial:
     * LED apagado, motor parado.
     */
    dir_motor = 0U;
    Atualiza_Saidas(0U);

    Start_Conv();

    while (1)
    {
        if (ADC_Complete())
        {
            data = Read_Data();

            duty = ADC_To_Duty(data);

            Atualiza_Saidas(duty);
        }
    }
}

/* ============================================================================
 * Clock: HSI 64 MHz
 * ============================================================================ */

void SystemClock_Config(void)
{
    RCC->CR |= RCC_CR_HSION;

    while ((RCC->CR & RCC_CR_HSIRDY) == 0U)
    {
    }

    RCC->CFGR &= ~RCC_CFGR_SW_Msk;

    while ((RCC->CFGR & RCC_CFGR_SWS_Msk) != 0U)
    {
    }

    RCC->CDCFGR1 &= ~(RCC_CDCFGR1_HPRE_Msk |
                      RCC_CDCFGR1_CDPPRE_Msk |
                      RCC_CDCFGR1_CDCPRE_Msk);

    RCC->CDCFGR2 &= ~(RCC_CDCFGR2_CDPPRE1_Msk |
                      RCC_CDCFGR2_CDPPRE2_Msk);

    SystemCoreClock = 64000000U;
}

/* ============================================================================
 * GPIO
 * ============================================================================ */

static void GPIO_Config(void)
{
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOBEN |
                    RCC_AHB4ENR_GPIOCEN |
                    RCC_AHB4ENR_GPIODEN;

    /*
     * PC4 como entrada analogica.
     */
    GPIOC->MODER |= GPIO_MODER_MODER4_Msk;
    GPIOC->PUPDR &= ~GPIO_PUPDR_PUPD4_Msk;

    /*
     * PC13 como entrada digital.
     */
    GPIOC->MODER &= ~GPIO_MODER_MODER13_Msk;
    GPIOC->PUPDR &= ~GPIO_PUPDR_PUPD13_Msk;

    /*
     * PC7 como TIM3_CH2, AF2.
     */
    GPIOC->MODER &= ~GPIO_MODER_MODER7_Msk;
    GPIOC->MODER |=  (2U << GPIO_MODER_MODER7_Pos);

    GPIOC->AFR[0] &= ~(0xFU << (4U * 7U));
    GPIOC->AFR[0] |=  (2U   << (4U * 7U));

    GPIOC->OTYPER &= ~GPIO_OTYPER_OT7;
    GPIOC->PUPDR  &= ~GPIO_PUPDR_PUPD7_Msk;

    /*
     * PB2 como saida de direcao.
     */
    GPIOB->MODER &= ~GPIO_MODER_MODER2_Msk;
    GPIOB->MODER |=  (1U << GPIO_MODER_MODER2_Pos);

    GPIOB->OTYPER &= ~GPIO_OTYPER_OT2;
    GPIOB->PUPDR  &= ~GPIO_PUPDR_PUPD2_Msk;

    /*
     * PD13 como saida de direcao.
     */
    GPIOD->MODER &= ~GPIO_MODER_MODER13_Msk;
    GPIOD->MODER |=  (1U << GPIO_MODER_MODER13_Pos);

    GPIOD->OTYPER &= ~GPIO_OTYPER_OT13;
    GPIOD->PUPDR  &= ~GPIO_PUPDR_PUPD13_Msk;

    /*
     * PD15 como TIM4_CH4, AF2, LED azul.
     */
    GPIOD->MODER &= ~GPIO_MODER_MODER15_Msk;
    GPIOD->MODER |=  (2U << GPIO_MODER_MODER15_Pos);

    GPIOD->AFR[1] &= ~(0xFU << (4U * (15U - 8U)));
    GPIOD->AFR[1] |=  (2U   << (4U * (15U - 8U)));

    GPIOD->OTYPER &= ~GPIO_OTYPER_OT15;
    GPIOD->PUPDR  &= ~GPIO_PUPDR_PUPD15_Msk;

    /*
     * Estado seguro inicial da ponte H.
     */
    GPIOB->BSRR = GPIO_BSRR_BR2;
    GPIOD->BSRR = GPIO_BSRR_BR13;
}

/* ============================================================================
 * TIM3 PWM Motor - 500 Hz
 * ============================================================================ */

static void TIM3_PWM_Motor_Config(void)
{
    RCC->APB1LENR |= RCC_APB1LENR_TIM3EN;

    TIM3->CR1 = 0U;
    TIM3->CR1 &= ~TIM_CR1_ARPE;

    TIM3->PSC = TIM3_PSC_MOTOR;
    TIM3->ARR = ARR_100_NIVEIS;
    TIM3->CCR2 = 0U;

    /*
     * Canal 2 em PWM mode 1, sem preload no CCR.
     */
    TIM3->CCMR1 &= ~(TIM_CCMR1_CC2S_Msk |
                     TIM_CCMR1_OC2M_Msk |
                     TIM_CCMR1_OC2PE);

    TIM3->CCMR1 |= (6U << TIM_CCMR1_OC2M_Pos);

    TIM3->CCER &= ~TIM_CCER_CC2P;
    TIM3->CCER |=  TIM_CCER_CC2E;

    TIM3->EGR |= TIM_EGR_UG;
    TIM3->CR1 |= TIM_CR1_CEN;
}

/* ============================================================================
 * TIM4 PWM LED Azul - 50 Hz
 * ============================================================================ */

static void TIM4_PWM_LED_Config(void)
{
    RCC->APB1LENR |= RCC_APB1LENR_TIM4EN;

    TIM4->CR1 = 0U;
    TIM4->CR1 &= ~TIM_CR1_ARPE;

    TIM4->PSC = TIM4_PSC_LED;
    TIM4->ARR = ARR_100_NIVEIS;
    TIM4->CCR4 = 0U;

    /*
     * Canal 4 em PWM mode 1, sem preload no CCR.
     */
    TIM4->CCMR2 &= ~(TIM_CCMR2_CC4S_Msk |
                     TIM_CCMR2_OC4M_Msk |
                     TIM_CCMR2_OC4PE);

    TIM4->CCMR2 |= (6U << TIM_CCMR2_OC4M_Pos);

    TIM4->CCER &= ~TIM_CCER_CC4P;
    TIM4->CCER |=  TIM_CCER_CC4E;

    TIM4->EGR |= TIM_EGR_UG;
    TIM4->CR1 |= TIM_CR1_CEN;
}

/* ============================================================================
 * TIM6 TRGO para ADC
 * ============================================================================ */

static void TIM6_TRGO_Config(void)
{
    RCC->APB1LENR |= RCC_APB1LENR_TIM6EN;

    TIM6->CR1 &= ~TIM_CR1_CEN;

    TIM6->PSC = TIM6_PSC_BASE_10KHZ;
    TIM6->ARR = TIM6_ARR_100HZ;

    /*
     * MMS = 010: Update Event como TRGO.
     */
    TIM6->CR2 &= ~TIM_CR2_MMS_Msk;
    TIM6->CR2 |=  TIM_CR2_MMS_1;

    TIM6->EGR |= TIM_EGR_UG;
    TIM6->SR  &= ~TIM_SR_UIF;
}

/* ============================================================================
 * ADC1 - PC4, canal 4, 10 bits, TIM6_TRGO
 * ============================================================================ */

static void ADC1_Config(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_ADC12EN;

    if ((ADC1->CR & ADC_CR_ADEN) != 0U)
    {
        ADC1->CR |= ADC_CR_ADDIS;

        while ((ADC1->CR & ADC_CR_ADEN) != 0U)
        {
        }
    }

    ADC1->CR = 0U;

    ADC1->CR &= ~ADC_CR_DEEPPWD;
    ADC1->CR |= ADC_CR_ADVREGEN;

    while ((ADC1->ISR & ADC_ISR_LDORDY) == 0U)
    {
    }

    /*
     * Clock do ADC = clock do sistema / 2.
     */
    ADC12_COMMON->CCR &= ~ADC_CCR_CKMODE_Msk;
    ADC12_COMMON->CCR |=  ADC_CCR_CKMODE_1;

    /*
     * Calibracao em single-ended.
     */
    ADC1->CR &= ~ADC_CR_ADCALDIF;
    ADC1->CR |=  ADC_CR_ADCAL;

    while ((ADC1->CR & ADC_CR_ADCAL) != 0U)
    {
    }

    for (volatile uint32_t i = 0U; i < 10000U; i++)
    {
        __NOP();
    }

    /*
     * Sequencia regular com 1 conversao.
     * Canal 4.
     */
    ADC1->SQR1 = 0U;
    ADC1->SQR1 &= ~ADC_SQR1_L_Msk;
    ADC1->SQR1 |=  ADC_SQR1_SQ1_2;

    /*
     * Tempo de amostragem: 32.5 ciclos.
     */
    ADC1->SMPR1 &= ~ADC_SMPR1_SMP4_Msk;
    ADC1->SMPR1 |=  ADC_SMPR1_SMP4_2;

    /*
     * Pre-selecao do canal 4.
     */
    ADC1->PCSEL |= ADC_PCSEL_PCSEL_4;

    /*
     * Resolucao de 10 bits.
     */
    ADC1->CFGR &= ~ADC_CFGR_RES_Msk;
    ADC1->CFGR |=  ADC_CFGR_RES_1 | ADC_CFGR_RES_0;

    /*
     * Overrun: dado novo sobrescreve o antigo.
     */
    ADC1->CFGR |= ADC_CFGR_OVRMOD;

    /*
     * Trigger externo:
     * EXTSEL = 13 -> TIM6_TRGO
     * EXTEN  = 01 -> borda de subida.
     */
    ADC1->CFGR &= ~(ADC_CFGR_EXTSEL_Msk |
                    ADC_CFGR_EXTEN_Msk);

    ADC1->CFGR |= (13U << ADC_CFGR_EXTSEL_Pos) |
                  ADC_CFGR_EXTEN_0;

    ADC1->IER |= ADC_IER_EOCIE;

    ADC1->ISR |= ADC_ISR_ADRDY;
    ADC1->CR  |= ADC_CR_ADEN;

    while ((ADC1->ISR & ADC_ISR_ADRDY) == 0U)
    {
    }
}

/* ============================================================================
 * EXTI PC13
 * ============================================================================ */

static void EXTI_PC13_Config(void)
{
    RCC->APB4ENR |= RCC_APB4ENR_SYSCFGEN;

    SYSCFG->EXTICR[3] &= ~SYSCFG_EXTICR4_EXTI13_Msk;
    SYSCFG->EXTICR[3] |=  SYSCFG_EXTICR4_EXTI13_PC;

    EXTI->RTSR1 |=  EXTI_RTSR1_TR13;
    EXTI->FTSR1 &= ~EXTI_FTSR1_TR13;

    EXTI->PR1 = EXTI_PR1_PR13;
    EXTI->IMR1 |= EXTI_IMR1_IM13;
}

/* ============================================================================
 * NVIC
 * ============================================================================ */

static void NVIC_Config(void)
{
    NVIC_SetPriority(ADC_IRQn, 5U);
    NVIC_EnableIRQ(ADC_IRQn);

    NVIC_SetPriority(EXTI15_10_IRQn, 10U);
    NVIC_EnableIRQ(EXTI15_10_IRQn);
}

/* ============================================================================
 * Start_Conv
 * ============================================================================ */

static void Start_Conv(void)
{
    ADC1->CR |= ADC_CR_ADSTART;

    TIM6->CNT = 0U;
    TIM6->SR &= ~TIM_SR_UIF;
    TIM6->CR1 |= TIM_CR1_CEN;
}

/* ============================================================================
 * Conversao ADC -> duty efetivo
 * ============================================================================ */

static uint8_t ADC_To_Duty(uint16_t adc_value)
{
    static uint16_t adc_min_seen = ADC_MAX_10_BITS;
    static uint16_t adc_max_seen = 0U;

    uint32_t span;
    uint32_t duty_normalizado;
    uint32_t duty_efetivo;

    if (adc_value > ADC_MAX_10_BITS)
    {
        adc_value = ADC_MAX_10_BITS;
    }

    /*
     * Atualiza faixa real observada do potenciometro.
     */
    if (adc_value < adc_min_seen)
    {
        adc_min_seen = adc_value;
    }

    if (adc_value > adc_max_seen)
    {
        adc_max_seen = adc_value;
    }

    dbg_adc_raw = adc_value;
    dbg_adc_min = adc_min_seen;
    dbg_adc_max = adc_max_seen;

    span = (uint32_t)(adc_max_seen - adc_min_seen);

    /*
     * Se ja existe uma faixa real suficiente, usa calibracao dinamica.
     * Isso aumenta bastante a variacao percebida quando o potenciometro
     * nao entrega a escala inteira 0..1023.
     */
    if (span >= ADC_DYNAMIC_MIN_SPAN)
    {
        if (adc_value <= (uint16_t)(adc_min_seen + ADC_STOP_MARGIN))
        {
            return 0U;
        }

        if (adc_value >= adc_max_seen)
        {
            duty_normalizado = PWM_MAX_DUTY;
        }
        else
        {
            duty_normalizado =
                (((uint32_t)(adc_value - adc_min_seen) * PWM_MAX_DUTY) +
                 (span / 2U)) / span;
        }
    }
    else
    {
        /*
         * Enquanto a calibracao dinamica ainda nao tem faixa suficiente,
         * usa a escala bruta do ADC.
         */
        if (adc_value <= ADC_STOP_MARGIN)
        {
            return 0U;
        }

        duty_normalizado =
            (((uint32_t)adc_value * PWM_MAX_DUTY) +
             (ADC_MAX_10_BITS / 2U)) / ADC_MAX_10_BITS;
    }

    if (duty_normalizado > PWM_MAX_DUTY)
    {
        duty_normalizado = PWM_MAX_DUTY;
    }

    if (duty_normalizado == 0U)
    {
        return 0U;
    }

    /*
     * Expansao perceptiva do motor:
     * - duty normalizado 1..100 vira uma faixa mais efetiva;
     * - motor nao fica preso em uma regiao fraca que quase nao gira;
     * - no minimo ainda para completamente.
     */
    duty_efetivo =
        MOTOR_MIN_EFFECTIVE_DUTY +
        ((duty_normalizado * (PWM_MAX_DUTY - MOTOR_MIN_EFFECTIVE_DUTY)) /
         PWM_MAX_DUTY);

    if (duty_efetivo > PWM_MAX_DUTY)
    {
        duty_efetivo = PWM_MAX_DUTY;
    }

    return (uint8_t)duty_efetivo;
}

/* ============================================================================
 * Atualiza motor
 * ============================================================================ */

static void Atualiza_Motor(uint8_t duty)
{
    if (duty > PWM_MAX_DUTY)
    {
        duty = PWM_MAX_DUTY;
    }

    dbg_duty_motor = duty;

    TIM3->CCR2 = duty;

    if (duty == 0U)
    {
        GPIOB->BSRR = GPIO_BSRR_BR2;
        GPIOD->BSRR = GPIO_BSRR_BR13;
    }
    else
    {
        if (dir_motor == 0U)
        {
            GPIOB->BSRR = GPIO_BSRR_BS2;
            GPIOD->BSRR = GPIO_BSRR_BR13;
        }
        else
        {
            GPIOB->BSRR = GPIO_BSRR_BR2;
            GPIOD->BSRR = GPIO_BSRR_BS13;
        }
    }
}

/* ============================================================================
 * Atualiza LED azul
 * ============================================================================ */

static void Atualiza_LED(uint8_t duty)
{
    uint8_t led_duty;

    if (duty > PWM_MAX_DUTY)
    {
        duty = PWM_MAX_DUTY;
    }

    /*
     * O LED acompanha exatamente o mesmo duty efetivo enviado ao motor.
     * Assim, se o motor aumenta, o LED aumenta.
     * Se o motor diminui, o LED diminui.
     */
    led_duty = duty;

    dbg_duty_led = led_duty;

#if LED_BLUE_ACTIVE_LOW
    TIM4->CCR4 = PWM_MAX_DUTY - led_duty;
#else
    TIM4->CCR4 = led_duty;
#endif
}

/* ============================================================================
 * Atualiza saidas
 * ============================================================================ */

static void Atualiza_Saidas(uint8_t duty)
{
    Atualiza_Motor(duty);
    Atualiza_LED(duty);
}

/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Sintetizador de sinais de ECG (normal e arritmias)
  * @author         : RA 188558 - EA701
  * @date           : 27/05/2026
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "stm32h7xx.h"
#include <stdint.h>
#include <string.h>

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "ecg_waveforms.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum {
    ECG_NORMAL_SIG = 0,
    ECG_BRADICARDIA,
    ECG_TAQUICARDIA,
    ECG_PVC_SIG,
    ECG_LBBB_SIG,
    ECG_COUNT
} ECG_Signal_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/*
 * TIM7 prescaler e ARR para taxa de amostragem do ECG.
 * Clock = 72 MHz, PSC = 199 -> base = 72 MHz / 200 = 360 kHz
 *
 * Normal  (360 Hz): ARR = 360000 / 360 - 1 = 999
 * Bradi   (180 Hz): ARR = 360000 / 180 - 1 = 1999
 * Taqui   (720 Hz): ARR = 360000 / 720 - 1 = 499
 */
#define TIM7_PSC            199U
#define TIM7_ARR_NORMAL     999U
#define TIM7_ARR_BRADI      1999U
#define TIM7_ARR_TAQUI      499U

#define DMAMUX2_REQ_DAC2_CH1   17U

#define DAC2_TSEL_TIM7      6U

/* USER CODE END PD */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */

/* Buffer em SRAM4 (dominio SRD, acessivel pelo BDMA2) */
static uint32_t dma_buffer[ECG_NORMAL_SIZE] __attribute__((section(".srd_bss")));

static volatile ECG_Signal_t sinal_atual = ECG_NORMAL_SIG;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */
void SystemClock_Config(void);
static void GPIO_Config(void);
static void Config_Timer(void);
static void Config_DAC(void);
static void Config_DMA(void);
static void Atualiza_LED(ECG_Signal_t sinal);
static void Atualiza_DMA(ECG_Signal_t sinal);
static void Atualiza_Timer(ECG_Signal_t sinal);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

static const uint32_t *Vetor_ECG(ECG_Signal_t sinal)
{
    switch (sinal)
    {
        case ECG_PVC_SIG:   return ecg_pvc;
        case ECG_LBBB_SIG:  return ecg_lbbb;
        default:            return ecg_normal;
    }
}

static uint16_t Tamanho_ECG(ECG_Signal_t sinal)
{
    switch (sinal)
    {
        case ECG_PVC_SIG:   return ECG_PVC_SIZE;
        case ECG_LBBB_SIG:  return ECG_LBBB_SIZE;
        default:            return ECG_NORMAL_SIZE;
    }
}

static uint32_t ARR_ECG(ECG_Signal_t sinal)
{
    switch (sinal)
    {
        case ECG_BRADICARDIA:  return TIM7_ARR_BRADI;
        case ECG_TAQUICARDIA:  return TIM7_ARR_TAQUI;
        default:               return TIM7_ARR_NORMAL;
    }
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
    /* USER CODE BEGIN 1 */
    /* USER CODE END 1 */

    /* MCU Configuration--------------------------------------------------------*/
    SystemClock_Config();

    /* USER CODE BEGIN 2 */
    GPIO_Config();
    Config_Timer();
    Config_DAC();
    Config_DMA();

    Atualiza_LED(ECG_NORMAL_SIG);

    memcpy(dma_buffer, ecg_normal, ECG_NORMAL_SIZE * sizeof(uint32_t));

    BDMA2_Channel0->CCR |= BDMA_CCR_EN;
    DAC2->CR |= DAC_CR_EN1;
    TIM7->CR1 |= TIM_CR1_CEN;
    /* USER CODE END 2 */

    /* Infinite loop */
    /* USER CODE BEGIN WHILE */
    while (1)
    {
        if (GPIOC->IDR & GPIO_IDR_ID13)
        {
            sinal_atual = (ECG_Signal_t)((sinal_atual + 1) % ECG_COUNT);

            Atualiza_LED(sinal_atual);
            Atualiza_DMA(sinal_atual);
            Atualiza_Timer(sinal_atual);

            while (GPIOC->IDR & GPIO_IDR_ID13)
            {
            }
        }
        /* USER CODE END WHILE */

        /* USER CODE BEGIN 3 */
    }
    /* USER CODE END 3 */
}

/* USER CODE BEGIN 4 */

/**
  * @brief  Clock: HSE 8 MHz bypass -> PLL1 -> 72 MHz
  *
  *         DIVM1 = 1, DIVN1 = 36 (x36), DIVP1 = 4 (/4)
  *         PLL input = 8 MHz, VCO = 288 MHz, PLLP = 72 MHz
  */
void SystemClock_Config(void)
{
    RCC->CR |= RCC_CR_HSEBYP;
    RCC->CR |= RCC_CR_HSEON;
    while (!(RCC->CR & RCC_CR_HSERDY))
    {
    }

    FLASH->ACR &= ~FLASH_ACR_LATENCY_Msk;
    FLASH->ACR |= FLASH_ACR_LATENCY_1WS;
    while ((FLASH->ACR & FLASH_ACR_LATENCY_Msk) != FLASH_ACR_LATENCY_1WS)
    {
    }

    RCC->CR &= ~RCC_CR_PLL1ON;
    while (RCC->CR & RCC_CR_PLL1RDY)
    {
    }

    RCC->PLLCKSELR &= ~(RCC_PLLCKSELR_PLLSRC_Msk | RCC_PLLCKSELR_DIVM1_Msk);
    RCC->PLLCKSELR |= RCC_PLLCKSELR_PLLSRC_HSE |
                       (1U << RCC_PLLCKSELR_DIVM1_Pos);

    RCC->PLLCFGR &= ~(RCC_PLLCFGR_PLL1FRACEN |
                       RCC_PLLCFGR_PLL1VCOSEL |
                       RCC_PLLCFGR_PLL1RGE_Msk);
    RCC->PLLCFGR |= RCC_PLLCFGR_PLL1RGE_3 |
                     RCC_PLLCFGR_DIVP1EN;

    RCC->PLL1DIVR = (35U << RCC_PLL1DIVR_N1_Pos) |
                    (3U  << RCC_PLL1DIVR_P1_Pos)  |
                    (1U  << RCC_PLL1DIVR_Q1_Pos)   |
                    (1U  << RCC_PLL1DIVR_R1_Pos);

    RCC->CR |= RCC_CR_PLL1ON;
    while (!(RCC->CR & RCC_CR_PLL1RDY))
    {
    }

    RCC->CDCFGR1 &= ~(RCC_CDCFGR1_HPRE_Msk |
                       RCC_CDCFGR1_CDPPRE_Msk |
                       RCC_CDCFGR1_CDCPRE_Msk);

    RCC->CDCFGR2 &= ~(RCC_CDCFGR2_CDPPRE1_Msk |
                       RCC_CDCFGR2_CDPPRE2_Msk);

    RCC->SRDCFGR &= ~RCC_SRDCFGR_SRDPPRE_Msk;

    RCC->CFGR &= ~RCC_CFGR_SW_Msk;
    RCC->CFGR |= RCC_CFGR_SW_PLL1;
    while ((RCC->CFGR & RCC_CFGR_SWS_Msk) != RCC_CFGR_SWS_PLL1)
    {
    }

    SystemCoreClock = 72000000U;
}

/**
  * @brief  GPIO: LEDs (PB0 Verde, PE1 Azul, PB14 Vermelho),
  *         Botao azul (PC13), PA6 analogico (DAC2_OUT1)
  */
static void GPIO_Config(void)
{
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOAEN |
                    RCC_AHB4ENR_GPIOBEN |
                    RCC_AHB4ENR_GPIOCEN |
                    RCC_AHB4ENR_GPIOEEN;

    /* PA6: modo analogico (DAC2_OUT1) */
    GPIOA->MODER |= GPIO_MODER_MODER6_Msk;
    GPIOA->PUPDR &= ~GPIO_PUPDR_PUPD6_Msk;

    /* PB0: saida push-pull (LED Verde) */
    GPIOB->MODER &= ~GPIO_MODER_MODER0_Msk;
    GPIOB->MODER |= (1U << GPIO_MODER_MODER0_Pos);
    GPIOB->OTYPER &= ~GPIO_OTYPER_OT0;
    GPIOB->BSRR = GPIO_BSRR_BR0;

    /* PB14: saida push-pull (LED Vermelho) */
    GPIOB->MODER &= ~GPIO_MODER_MODER14_Msk;
    GPIOB->MODER |= (1U << GPIO_MODER_MODER14_Pos);
    GPIOB->OTYPER &= ~GPIO_OTYPER_OT14;
    GPIOB->BSRR = GPIO_BSRR_BR14;

    /* PE1: saida push-pull (LED Azul) */
    GPIOE->MODER &= ~GPIO_MODER_MODER1_Msk;
    GPIOE->MODER |= (1U << GPIO_MODER_MODER1_Pos);
    GPIOE->OTYPER &= ~GPIO_OTYPER_OT1;
    GPIOE->BSRR = GPIO_BSRR_BR1;

    /* PC13: entrada digital (botao azul, ativo alto) */
    GPIOC->MODER &= ~GPIO_MODER_MODER13_Msk;
    GPIOC->PUPDR &= ~GPIO_PUPDR_PUPD13_Msk;
}

/**
  * @brief  TIM7: TRGO para DAC2, 360 Hz (taxa de amostragem padrao)
  *         72 MHz / ((199+1) * (999+1)) = 360 Hz
  */
static void Config_Timer(void)
{
    RCC->APB1LENR |= RCC_APB1LENR_TIM7EN;

    TIM7->CR1 &= ~TIM_CR1_CEN;

    TIM7->PSC = TIM7_PSC;
    TIM7->ARR = TIM7_ARR_NORMAL;

    TIM7->CR2 &= ~TIM_CR2_MMS_Msk;
    TIM7->CR2 |= TIM_CR2_MMS_1;

    TIM7->EGR |= TIM_EGR_UG;
    TIM7->SR &= ~TIM_SR_UIF;
}

/**
  * @brief  DAC2 Canal 1: trigger por TIM7_TRGO, DMA habilitado
  *         Saida em PA6
  */
static void Config_DAC(void)
{
    RCC->APB4ENR |= RCC_APB4ENR_DAC2EN;

    DAC2->CR = 0U;

    DAC2->CR |= DAC_CR_TEN1 |
                (DAC2_TSEL_TIM7 << DAC_CR_TSEL1_Pos) |
                DAC_CR_DMAEN1;
}

/**
  * @brief  BDMA2 Canal 0 + DMAMUX2: memoria (SRAM4) -> DAC2->DHR12R1
  *         Modo circular, 32 bits, vetor ecg_normal inicial
  */
static void Config_DMA(void)
{
    RCC->AHB4ENR |= RCC_AHB4ENR_BDMA2EN;

    BDMA2_Channel0->CCR = 0U;

    DMAMUX2_Channel0->CCR = DMAMUX2_REQ_DAC2_CH1;

    BDMA2_Channel0->CCR = BDMA_CCR_DIR  |
                          BDMA_CCR_CIRC |
                          BDMA_CCR_MINC |
                          BDMA_CCR_PSIZE_1 |
                          BDMA_CCR_MSIZE_1;

    BDMA2_Channel0->CPAR  = (uint32_t)&DAC2->DHR12R1;
    BDMA2_Channel0->CM0AR = (uint32_t)dma_buffer;
    BDMA2_Channel0->CNDTR = ECG_NORMAL_SIZE;
}

/**
  * @brief  Atualiza LEDs conforme o sinal selecionado
  *         0-Normal:  Verde       (PB0)
  *         1-Bradi:   Ciano       (PB0 + PE1)
  *         2-Taqui:   Amarelo     (PB0 + PB14)
  *         3-PVC:     Azul        (PE1)
  *         4-LBBB:    Vermelho    (PB14)
  */
static void Atualiza_LED(ECG_Signal_t sinal)
{
    GPIOB->BSRR = GPIO_BSRR_BR0 | GPIO_BSRR_BR14;
    GPIOE->BSRR = GPIO_BSRR_BR1;

    switch (sinal)
    {
        case ECG_NORMAL_SIG:
            GPIOB->BSRR = GPIO_BSRR_BS0;
            break;

        case ECG_BRADICARDIA:
            GPIOB->BSRR = GPIO_BSRR_BS0;
            GPIOE->BSRR = GPIO_BSRR_BS1;
            break;

        case ECG_TAQUICARDIA:
            GPIOB->BSRR = GPIO_BSRR_BS0 | GPIO_BSRR_BS14;
            break;

        case ECG_PVC_SIG:
            GPIOE->BSRR = GPIO_BSRR_BS1;
            break;

        case ECG_LBBB_SIG:
            GPIOB->BSRR = GPIO_BSRR_BS14;
            break;

        default:
            break;
    }
}

/**
  * @brief  Atualiza DMA: muda vetor e numero de amostras apenas se necessario.
  *         Desabilita BDMA2, atualiza se o vetor mudou, reabilita BDMA2.
  */
static void Atualiza_DMA(ECG_Signal_t sinal)
{
    static ECG_Signal_t sinal_anterior = ECG_NORMAL_SIG;

    const uint32_t *novo_vetor  = Vetor_ECG(sinal);
    const uint32_t *vetor_ant   = Vetor_ECG(sinal_anterior);
    uint16_t novo_tamanho       = Tamanho_ECG(sinal);

    BDMA2_Channel0->CCR &= ~BDMA_CCR_EN;

    if (novo_vetor != vetor_ant)
    {
        memcpy(dma_buffer, novo_vetor, novo_tamanho * sizeof(uint32_t));
        BDMA2_Channel0->CM0AR = (uint32_t)dma_buffer;
        BDMA2_Channel0->CNDTR = novo_tamanho;
    }

    BDMA2_Channel0->CCR |= BDMA_CCR_EN;

    sinal_anterior = sinal;
}

/**
  * @brief  Atualiza Timer: muda ARR apenas se a frequencia mudou.
  *         Desabilita TIM7, atualiza se necessario, reabilita TIM7.
  */
static void Atualiza_Timer(ECG_Signal_t sinal)
{
    static ECG_Signal_t sinal_anterior = ECG_NORMAL_SIG;

    uint32_t novo_arr = ARR_ECG(sinal);
    uint32_t arr_ant  = ARR_ECG(sinal_anterior);

    TIM7->CR1 &= ~TIM_CR1_CEN;

    if (novo_arr != arr_ant)
    {
        TIM7->ARR = novo_arr;
        TIM7->EGR |= TIM_EGR_UG;
        TIM7->SR &= ~TIM_SR_UIF;
    }

    TIM7->CR1 |= TIM_CR1_CEN;

    sinal_anterior = sinal;
}

/* USER CODE END 4 */

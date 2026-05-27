# EA701 — Controle de Motor com Potenciometro e LED Azul

Projeto implementado em C/CMSIS para NUCLEO-144 STM32H7A3ZITxQ.

## Funcionalidade

- Potenciometro em PC4, ligado entre 3,3 V e GND, com cursor no PC4.
- ADC1 canal 4 em 10 bits, tempo de amostragem de 32,5 ciclos.
- TIM6 gera TRGO por Update Event para disparar o ADC por hardware.
- ADC gera interrupcao de fim de conversao; a ISR atualiza `pot_valor` e `flag`.
- PWM do motor em PC7/TIM3_CH2, 500 Hz, ARR = 99.
- Ponte H L298: PB2 e PD13 como GPIOs de direcao.
- LED azul em PD15/TIM4_CH4, 50 Hz, ARR = 99.
- Botao azul em PC13 com EXTI por borda de subida; a ISR alterna `dir_motor`.

## Prescalers adotados com clock de 64 MHz

- TIM3 motor: PSC = 1279, ARR = 99  -> 500 Hz.
- TIM4 LED: PSC = 12799, ARR = 99   -> 50 Hz.
- TIM6 trigger: PSC = 6399, ARR = 99 -> base 10 kHz e TRGO 100 Hz.

## Observacao importante

A entrega foi preparada usando o projeto enviado como base, substituindo a logica antiga do keypad pela logica do potenciometro, ADC, botao PC13, PWM do LED azul e PWM do motor.

Depois de importar o projeto no STM32CubeIDE, faca Clean Project e Build Project para regenerar os objetos da pasta Debug.

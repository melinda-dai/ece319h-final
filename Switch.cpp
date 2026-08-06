/*
 * Switch.cpp
 *
 *  Created on: Nov 5, 2023
 *      Author:
 */
#include <ti/devices/msp/msp.h>
#include "../inc/LaunchPad.h"
// LaunchPad.h defines all the indices into the PINCM table

void Switch_Init(void){
  IOMUX->SECCFG.PINCM[PA28INDEX] = 0x00040081; // input, no pull
  IOMUX->SECCFG.PINCM[PA27INDEX] = 0x00040081; // input, no pull
  IOMUX->SECCFG.PINCM[PA16INDEX] = 0x00040081; // input, no pull
}

// return current state of switches
// bit0 = PA28
// bit1 = PA27
// bit2 = PA16
uint32_t Switch_In(void){
  uint32_t data = GPIOA->DIN31_0;

  uint32_t a = (data >> 28) & 1;
  uint32_t b = (data >> 27) & 1;
  uint32_t c = (data >> 16) & 1;

  return (c) | (b<<1) | (a<<2);
}
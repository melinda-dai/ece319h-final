// Sound.cpp
// Runs on MSPM0
// Sound assets in sounds/sounds.h
// your data 
#include <stdint.h>
#include <ti/devices/msp/msp.h>
#include "Sound.h"
// #include "sounds/sounds.h"
#include "../inc/DAC.h"
#include "../inc/Timer.h"
#include "../inc/LaunchPad.h" // I added this
#include "ourSounds.h"

volatile uint32_t soundIndex = 0;
volatile uint32_t soundCount = 0;
const uint8_t *soundPtr = 0;

const uint32_t SOUND_PERIOD = 7273; // 80MHz / 11kHz

void SysTick_IntArm(uint32_t period, uint32_t priority){
  SysTick->CTRL = 0;
  SysTick->LOAD = period - 1;
  SysTick->VAL = 0;
  SCB->SHP[1] = (SCB->SHP[1] & 0x00FFFFFF) | (priority << 30);
  SysTick->CTRL = 0x07;
}

void Sound_Init(void){
  DAC_Init();
  soundIndex = 0;
  soundCount = 0;
  soundPtr = 0;

  SysTick_IntArm(SOUND_PERIOD, 0);
  SysTick->CTRL = 0;    // off until a sound starts
  DAC_Out(2048);        // idle at midscale
}

extern "C" void SysTick_Handler(void);
void SysTick_Handler(void){
  if((soundPtr == 0) || (soundIndex >= soundCount)){
    SysTick->CTRL = 0;  // stop playback
    DAC_Out(2048);      // idle
    return;
  }

  DAC_Out(((uint32_t)soundPtr[soundIndex]) << 4); // 8-bit -> 12-bit
  soundIndex++;
}

void Sound_Start(const uint8_t *pt, uint32_t count){
  if((pt == 0) || (count == 0)){
    SysTick->CTRL = 0;
    soundPtr = 0;
    soundCount = 0;
    soundIndex = 0;
    DAC_Out(2048);
    return;
  }

  soundPtr = pt;
  soundCount = count;
  soundIndex = 0;

  SysTick->LOAD = SOUND_PERIOD - 1;
  SysTick->VAL = 0;
  SysTick->CTRL = 0x07;
}

void Sound_Shoot(void){
  Sound_Start(shoot, shoot_len);
}

void Sound_Music(void){
  // Sound_Start(music, music_len);
}

void Sound_Over(void){
  Sound_Start(gameover, gameover_len);
}

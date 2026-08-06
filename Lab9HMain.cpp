// Lab9HMain.cpp
// Runs on MSPM0G3507
// Lab 9 ECE319H
// Your name
// Last Modified: January 12, 2026

#include <stdio.h>
#include <stdint.h>
#include <ti/devices/msp/msp.h>
#include "../inc/ST7735.h"
#include "../inc/Clock.h"
#include "../inc/LaunchPad.h"
#include "../inc/TExaS.h"
#include "../inc/Timer.h"
#include "../inc/SlidePot.h"
#include "../inc/DAC.h"

#include "SmallFont.h"
#include "LED.h"
#include "Switch.h"
#include "Sound.h"
#include "ourSounds.h"
//#include "images/images.h"
#include "ourimages/over.h"
#include "ourimages/mole.h"
#include "ourimages/background.h"
#include "ourimages/mallet.h"


extern "C" void __disable_irq(void);
extern "C" void __enable_irq(void);
extern "C" void TIMG12_IRQHandler(void);


// TODO LEFT
// fix gameover for different languages NO SPACE
// Sound
// The game's not working


//--------------------------------------------------------------------------------------------------GAMEPLAY

typedef enum {
  STATE_HOME,
  STATE_PLAYING,
  STATE_GAMEOVER
} GameState_t;

typedef enum {
  LANG_ENGLISH,
  LANG_SPANISH
} Language_t;

typedef enum {
  DIFF_EASY,
  DIFF_MEDIUM,
  DIFF_HARD
} Difficulty_t;

volatile GameState_t State = STATE_HOME;
volatile Language_t GameLanguage = LANG_ENGLISH;
volatile Difficulty_t Difficulty = DIFF_MEDIUM;

volatile uint32_t ButtonsMail = 0;
volatile uint32_t TickFlag = 0;

volatile uint32_t Score = 0;
volatile uint32_t Target = 0;
volatile uint32_t TimeLeft = 30;
volatile uint32_t StartWindow = 30;

uint32_t LastButtons = 0;
uint32_t NeedRedraw = 1;

const int16_t AX = 8;
const int16_t BX = 47;
const int16_t CX = 85;
const int16_t Y  = 101;

const uint16_t *ASpriteOff;
const uint16_t *ASpriteOn;
const uint16_t *BSpriteOff;
const uint16_t *BSpriteOn;
const uint16_t *CSpriteOff;
const uint16_t *CSpriteOn;

volatile int32_t MoleY = 104;      // current mole bottom y
volatile uint32_t MoleDropping = 0;
const int32_t MoleStartY = 104;    // fully visible position
const int32_t HoleY = 99;          // top edge of hole
const int32_t DropStep = 4;        // pixels per tick
volatile int32_t PrevMoleY = 104;

volatile int32_t MalletX = 0;
volatile int32_t MalletY = 0;
volatile int32_t PrevMalletY = 0;
volatile uint32_t MalletVisible = 0;

#define TIMERBAR_X 4
#define TIMERBAR_Y 4
#define TIMERBAR_W 9
#define TIMERBAR_H 7
#define TIMERBAR_GAP 0

const uint16_t textColor = 0x1F3F;
const uint16_t bgColor = 0x71FB;

volatile uint32_t GameOverDelay = 0;

#define TITLE_Y 65
#define TITLE_TRANSPARENT 0x3EDF
#define TITLE_OTHER1 0x46DF
#define MALLET_TRANSPARENT1 0x46FF
#define MALLET_TRANSPARENT2 0x46DF

volatile uint32_t TimeExpired = 0;



void DrawTimerBar(void){
  ST7735_FillRect((TIMERBAR_X-2), (TIMERBAR_Y - 1), (TIMERBAR_W * 5) + 8, TIMERBAR_H + 2, 0x71FB);
  for(int i = 0; i < 5; i++){
    int16_t x = TIMERBAR_X + i*(TIMERBAR_W + TIMERBAR_GAP);
    int32_t threshold = (i * StartWindow)/5;

    if(TimeLeft > threshold){
      ST7735_FillRect(x, TIMERBAR_Y, TIMERBAR_W, TIMERBAR_H, 0xA5DF);
    }
    else{
      ST7735_FillRect(x, TIMERBAR_Y, TIMERBAR_W, TIMERBAR_H, 0x71FB);
    }
  }
}

void DrawTransparentBitmap(int16_t x, int16_t y, const uint16_t *img, int16_t w, int16_t h, uint16_t c1, uint16_t c2){
  for(int16_t row = 0; row < h; row++){
    int16_t screenY = y - row;
    if(screenY >= 0 && screenY < 160){
      for(int16_t col = 0; col < w; col++){
        int16_t screenX = x + col;
        if(screenX >= 0 && screenX < 128){
          uint16_t color = img[row*w + col];
          if(color != c1 && color != c2){
            ST7735_DrawPixel(screenX, screenY, color);
          }
        }
      }
    }
  }
}

void DrawGameTitle(void){
  if(GameLanguage == LANG_ENGLISH){
    DrawTransparentBitmap((128 - ETITLE_WIDTH)/2, TITLE_Y, englishtitle, ETITLE_WIDTH, ETITLE_HEIGHT, TITLE_TRANSPARENT, TITLE_OTHER1);
  }else{
    DrawTransparentBitmap(((128 - STITLE_WIDTH)/2), TITLE_Y, spanishtitle, STITLE_WIDTH, STITLE_HEIGHT, TITLE_TRANSPARENT, TITLE_OTHER1);
  }
}

// ****note to ECE319K students****
// the data sheet says the ADC does not work when clock is 80 MHz
// however, the ADC seems to work on my boards at 80 MHz
// I suggest you try 80MHz, but if it doesn't work, switch to 40MHz
void PLL_Init(void){ // set phase lock loop (PLL)
  // Clock_Init40MHz(); // run this line for 40MHz
  Clock_Init80MHz(0);   // run this line for 80MHz
}

//found a way to get a random number through research
uint32_t M=1;
uint32_t Random32(void){
  M = 1664525*M+1013904223;
  return M;
}
uint32_t Random(uint32_t n){
  return (Random32()>>16)%n;
}

SlidePot Sensor(1650,272); // needs calibration

// games  engine runs at 30Hz
void TIMG12_IRQHandler(void){
  if((TIMG12->CPU_INT.IIDX) == 1){
    GPIOB->DOUTTGL31_0 = GREEN;
    GPIOB->DOUTTGL31_0 = GREEN;

    Sensor.Save(Sensor.In());
    ButtonsMail = Switch_In();

    if(State == STATE_PLAYING){
      if(TimeLeft > 0 && !MoleDropping){
        TimeLeft--;
        if(TimeLeft == 0){
          TimeExpired = 1;
        }
      }
    }

    TickFlag = 1;

    GPIOB->DOUTTGL31_0 = GREEN;
  }
}

uint8_t TExaS_LaunchPadLogicPB27PB26(void){
  return (0x80|((GPIOB->DOUT31_0>>26)&0x03));
}

// use main1 to observe special characters
int main1(void){ // main1
    char l;
  __disable_irq();
  PLL_Init(); // set bus speed
  LaunchPad_Init();
  ST7735_InitPrintf(INITR_BLACKTAB); // INITR_REDTAB for AdaFruit, INITR_BLACKTAB for HiLetGo
  ST7735_FillScreen(0x0000);            // set screen to black
  for(int myPhrase=0; myPhrase<= 2; myPhrase++){
    for(int myL=0; myL<= 3; myL++){
         //ST7735_OutString((char *)Phrases[LANGUAGE][myL]);
      //ST7735_OutChar(' ');
         //ST7735_OutString((char *)Phrases[myPhrase][myL]);
      //ST7735_OutChar(13);
    }
  }
  Clock_Delay1ms(3000);
  ST7735_FillScreen(0x0000);       // set screen to black
  l = 128;
  while(1){
    Clock_Delay1ms(2000);
    for(int j=0; j < 3; j++){
      for(int i=0;i<16;i++){
        ST7735_SetCursor(7*j+0,i);
        ST7735_OutUDec(l);
        ST7735_OutChar(' ');
        ST7735_OutChar(' ');
        ST7735_SetCursor(7*j+4,i);
        ST7735_OutChar(l);
        l++;
      }
    }
  }
}

// use main2 to observe graphics
// int main2(void){ // main2
//   __disable_irq();
//   PLL_Init(); // set bus speed
//   LaunchPad_Init();
//   ST7735_InitPrintf(INITR_BLACKTAB); // INITR_REDTAB for AdaFruit, INITR_BLACKTAB for HiLetGo
//   ST7735_FillScreen(ST7735_BLACK);
//   // ST7735_DrawBitmap(22, 159, PlayerShip0, 18,8); // player ship bottom
//   // ST7735_DrawBitmap(53, 151, Bunker0, 18,5);
//   // ST7735_DrawBitmap(42, 159, PlayerShip1, 18,8); // player ship bottom
//   // ST7735_DrawBitmap(62, 159, PlayerShip2, 18,8); // player ship bottom
//   // ST7735_DrawBitmap(82, 159, PlayerShip3, 18,8); // player ship bottom
//   // ST7735_DrawBitmap(0, 9, SmallEnemy10pointA, 16,10);
//   // ST7735_DrawBitmap(20,9, SmallEnemy10pointB, 16,10);
//   // ST7735_DrawBitmap(40, 9, SmallEnemy20pointA, 16,10);
//   // ST7735_DrawBitmap(60, 9, SmallEnemy20pointB, 16,10);
//   // ST7735_DrawBitmap(80, 9, SmallEnemy30pointA, 16,10);

//   // for(uint32_t t=500;t>0;t=t-5){
//   //   SmallFont_OutVertical(t,104,6); // top left
//   //   Clock_Delay1ms(50);              // delay 50 msec
//   // }
//   ST7735_FillScreen(0x0000);   // set screen to black
//   Switch_Init();
  
//   while(1){
//     uint32_t x = Switch_In();

//     ST7735_SetCursor(0,0);
//     ST7735_OutString((char*)"Raw:   ");
//     ST7735_OutUDec(x);
//     ST7735_OutString((char*)"   ");

//     ST7735_SetCursor(0,2);
//     ST7735_OutString((char*)"PA28: ");
//     ST7735_OutUDec(x & 1);
//     ST7735_OutString((char*)"   ");

//     ST7735_SetCursor(0,3);
//     ST7735_OutString((char*)"PA27: ");
//     ST7735_OutUDec((x >> 1) & 1);
//     ST7735_OutString((char*)"   ");

//     ST7735_SetCursor(0,4);
//     ST7735_OutString((char*)"PA16: ");
//     ST7735_OutUDec((x >> 2) & 1);
//     ST7735_OutString((char*)"   ");

//     Clock_Delay1ms(100);
//   }
// }

// use main3 to test switches and LEDs

int main3(void){
  __disable_irq();
  PLL_Init();
  LaunchPad_Init();
  ST7735_InitPrintf(INITR_BLACKTAB);
  ST7735_FillScreen(ST7735_BLACK);
  Switch_Init();
  __enable_irq();

  while(1){
    uint32_t data = GPIOA->DIN31_0;

    ST7735_SetCursor(0,0);
    ST7735_OutString((char*)"PA28: ");
    ST7735_OutUDec((data >> 28) & 1);
    ST7735_OutString((char*)"   ");

    ST7735_SetCursor(0,1);
    ST7735_OutString((char*)"PA27: ");
    ST7735_OutUDec((data >> 27) & 1);
    ST7735_OutString((char*)"   ");

    ST7735_SetCursor(0,2);
    ST7735_OutString((char*)"PA16: ");
    ST7735_OutUDec((data >> 16) & 1);
    ST7735_OutString((char*)"   ");

    Clock_Delay1ms(100);
  }
}




//HELPER FUNCTIONS-------------------------------------------------------


#define MOLE_TRANSPARENT 0x3F3F
#define MOLE_CLOSE 0x373F

void DrawSpriteIntoHole(int16_t x, int16_t y, const uint16_t *img, int16_t w, int16_t h, int16_t holeY){
  for(int16_t row = 0; row < h; row++){
    int16_t screenY = y - row;

    // only draw if above the hole
    if(screenY <= holeY){

      for(int16_t col = 0; col < w; col++){
        uint16_t color = img[row*w + col];

        if(color != MOLE_TRANSPARENT && color != MOLE_CLOSE){
          ST7735_DrawPixel(x + col, screenY, color);
        }
      }

    }
  }
}

void RestoreBackgroundRect(int16_t x, int16_t y, int16_t w, int16_t h){
  for(int16_t row = 0; row < h; row++){
    int16_t screenY = y - row;
    if(screenY >= 0 && screenY < 160){
      for(int16_t col = 0; col < w; col++){
        int16_t screenX = x + col;
        if(screenX >= 0 && screenX < 128){
          int32_t index = (159 - screenY) * BACKGROUND_WIDTH + screenX;
          if(index >= 0 && index < (BACKGROUND_WIDTH * BACKGROUND_HEIGHT)){
            uint16_t color = background[index];
            ST7735_DrawPixel(screenX, screenY, color);
          }
        }
      }
    }
  }
}

void UpdateMallet(void){
  RestoreBackgroundRect(MalletX, PrevMalletY, MALLET_WIDTH, MALLET_HEIGHT);

  if(MalletVisible == 1){
    DrawTransparentBitmap(MalletX, MalletY, mallet, MALLET_WIDTH, MALLET_HEIGHT, MALLET_TRANSPARENT1, MALLET_TRANSPARENT2);
    PrevMalletY = MalletY;
  }
}


void UpdateMole(void){
  int16_t x;
  if(Target == 0){
    x = AX;
  }else if(Target == 1){
    x = BX;
  }else{
    x = CX;
  }
  RestoreBackgroundRect(x, PrevMoleY, MOLE_WIDTH, MOLE_HEIGHT);
  DrawSpriteIntoHole(x, MoleY, mole, MOLE_WIDTH, MOLE_HEIGHT, HoleY);
  PrevMoleY = MoleY;
}

void UpdateScore(void){
  char buffer[10];
  sprintf(buffer, "%u", Score); //found online
  int i = 0;
  while(buffer[i]){
    ST7735_DrawChar(26 + i*6, 135, buffer[i], 0x1F3F, 0x71FB, 2);
    i++;
  }
}

uint32_t DifficultyToWindow(Difficulty_t d){
  if (d == DIFF_EASY) {
    return 22;
  }
  if (d == DIFF_MEDIUM) {
    return 17;
  }
  if (d == DIFF_HARD) {
    return 14;
  }
  else {
    return 17;
  }
}

Difficulty_t PositionToDifficulty(uint32_t pos){
  if(pos < 667)return DIFF_EASY;
  if(pos < 1334) return DIFF_MEDIUM;
  return DIFF_HARD;
}

const char* DifficultyString(Language_t lang, Difficulty_t diff){
  if(lang == LANG_ENGLISH){
    if(diff == DIFF_EASY) return "EASY";
    
    if(diff == DIFF_MEDIUM) return "MEDIUM";
    if(diff == DIFF_HARD) return "HARD";
  }else{
    if(diff == DIFF_EASY) return "FACIL";
    if(diff == DIFF_MEDIUM) return "MEDIO";
    if(diff == DIFF_HARD) return "DIFICIL";
  }
  return "";
}

void DrawButtonLabels(void){
  ST7735_SetCursor(2, 15);
  ST7735_OutString((char*)"A");
  
  ST7735_SetCursor(10, 15);
  ST7735_OutString((char*)"B");

  ST7735_SetCursor(18, 15);
  ST7735_OutString((char*)"C");
}

void DrawStringBg(int x, int y, const char *pt, uint16_t textColor, uint16_t bgColor, uint8_t size){
  int i = 0;
  while(pt[i]){
    ST7735_DrawChar(x + i*(6*size), y, pt[i], textColor, bgColor, size);
    i++;
  }
}

void DrawPlayScreen(void){
  ST7735_DrawBitmap(0, 159, background, BACKGROUND_WIDTH, BACKGROUND_HEIGHT);
  //ST7735_FillRect(5, 142, 50, 20, 0x71FB);
  
  DrawGameTitle();
  UpdateScore();
  DrawTimerBar();
  DrawTransparentBitmap(5, 152, star, 20, 20, 0xFDD4, 0xDDDD);

  if(Target == 0){
    DrawSpriteIntoHole(AX, MoleY, mole, MOLE_WIDTH, MOLE_HEIGHT, HoleY);
  }else if(Target == 1){
    DrawSpriteIntoHole(BX, MoleY, mole, MOLE_WIDTH, MOLE_HEIGHT, HoleY);
  }else{
    DrawSpriteIntoHole(CX, MoleY, mole, MOLE_WIDTH, MOLE_HEIGHT, HoleY);
  }

  if(MalletVisible == 1){
    DrawTransparentBitmap(MalletX, MalletY, mallet, MALLET_WIDTH, MALLET_HEIGHT, MALLET_TRANSPARENT1, MALLET_TRANSPARENT2);
  }

  PrevMoleY = MoleY;
  PrevMalletY = MalletY;

  //DrawButtonLabels();
}

void DrawGameoverScreen(void) {
  uint16_t yellow = 0xFFE0;
  uint16_t green  = 0x07E0;
  ST7735_DrawBitmap(0, 159, overbg, BACKGROUND_WIDTH, BACKGROUND_HEIGHT);

  if(GameLanguage == LANG_ENGLISH){
    DrawStringBg(8, 10, "GAME OVER", 0xFFFF, 0x71FB, 2);
    DrawStringBg(16, 100, "SCORE: ", textColor, bgColor, 2);
    DrawStringBg(30, 120, "RETURN [B]", green,  0x71FB, 1);
  } else {
    // DrawStringBg(2,  20, "FIN", 0xFFFF, 0x71FB, 2);
    // DrawStringBg(2,  50, "DEL", 0xFFFF, 0x71FB, 2);
    // DrawStringBg(2,  80, "JUEGO", 0xFFFF, 0x71FB, 2);
    // DrawStringBg(16, 123, "PUNTOS: ", textColor, bgColor, 2);
    // DrawStringBg(2, 140, "VOLVER [B]", green,  0x71FB, 1);
    DrawStringBg(45, 10, "FIN", 0xFFFF, 0x71FB, 2);
    DrawStringBg(16, 100, "PUNTOS: ", textColor, bgColor, 2);
    DrawStringBg(30, 120, "VOLVER [B]", green,  0x71FB, 1);
  }

  char buffer[10];
  sprintf(buffer, "%u", Score); //found online

  int i = 0;
  while(buffer[i]){
    ST7735_DrawChar(100 + i*6, 100, buffer[i], textColor, bgColor, 2);
    i++;
  }
  
  DrawButtonLabels();
}


void DrawHomeStatic(void){
  ST7735_DrawBitmap(0, 159, background, BACKGROUND_WIDTH, BACKGROUND_HEIGHT);
  DrawGameTitle();
  ST7735_FillRect(10, 70, 108, 70, 0x71FB);
}

void DrawPlayStatic(void){
  ST7735_DrawBitmap(0, 159, background, BACKGROUND_WIDTH, BACKGROUND_HEIGHT);
  DrawGameTitle();
  DrawTransparentBitmap(5, 152, star, 20, 20, 0xFDD4, 0xDDDD);
}

void DrawHomeMenuText(void){
  // only clear inside the menu box, not the whole screen
  ST7735_FillRect(16, 77, 96, 56, bgColor);

  if(GameLanguage == LANG_ENGLISH){
    DrawStringBg(16,  77, "MODE:",          textColor, bgColor, 1);
    DrawStringBg(50,  77, DifficultyString(GameLanguage, Difficulty), textColor, bgColor, 1);

    DrawStringBg(16,  93, "LANG: ENGLISH",  textColor, bgColor, 1);

    DrawStringBg(16, 109, "A: LANGUAGE",    textColor, bgColor, 1);
    DrawStringBg(16, 123, "B: START",       textColor, bgColor, 1);
  }else{
    DrawStringBg(16,  77, "MODO:",            textColor, bgColor, 1);
    DrawStringBg(50,  77, DifficultyString(GameLanguage, Difficulty), textColor, bgColor, 1);

    DrawStringBg(16,  93, "IDIOMA: ESPA\xA5OL",  textColor, bgColor, 1);

    DrawStringBg(16, 109, "A: IDIOMA",        textColor, bgColor, 1);
    DrawStringBg(16, 123, "B: EMPEZAR",       textColor, bgColor, 1);
  }
}


void DrawPlayDynamic(void){
  UpdateScore();
  DrawTimerBar();
  DrawTransparentBitmap(5, 152, star, 20, 20, 0xFDD4, 0xDDDD);

  if(Target == 0){
    DrawSpriteIntoHole(AX, MoleY, mole, MOLE_WIDTH, MOLE_HEIGHT, HoleY);
  }else if(Target == 1){
    DrawSpriteIntoHole(BX, MoleY, mole, MOLE_WIDTH, MOLE_HEIGHT, HoleY);
  }else{
    DrawSpriteIntoHole(CX, MoleY, mole, MOLE_WIDTH, MOLE_HEIGHT, HoleY);
  }

  if(MalletVisible == 1){
    DrawTransparentBitmap(MalletX, MalletY, mallet, MALLET_WIDTH, MALLET_HEIGHT, MALLET_TRANSPARENT1, MALLET_TRANSPARENT2);
  }
  PrevMoleY = MoleY;
  PrevMalletY = MalletY;
}

void DrawHomeScreen(void){
  DrawHomeStatic();
  DrawHomeMenuText();
  DrawButtonLabels();
}


void UpdateDifficultyLED(void){
  // turn ALL LEDs off first
  LED_Init();

  if(Difficulty == DIFF_EASY){
    LED_On(1<<19);
  }
  else if(Difficulty == DIFF_MEDIUM){
    LED_On(1<<17);
  }
  else{
    LED_On(1<<16);
  }
}

//extern volatile uint32_t SysTickCount;
// checking dac and sound
int main4(void){
  __disable_irq();
  PLL_Init();
  LaunchPad_Init();
  Sound_Init();
  __enable_irq();

  while(1){
    Sound_Shoot();
    Clock_Delay1ms(1000);
  }
}

// ALL ST7735 OUTPUT MUST OCCUR IN MAIN
 int main(void){
  __disable_irq();
  PLL_Init();
  LaunchPad_Init();
  ST7735_InitPrintf(INITR_BLACKTAB);
  ST7735_FillScreen(ST7735_BLACK);

  Sensor.Init();     // PB18 slidepot
  Switch_Init();     // switches
  LED_Init();        // LEDs
  Sound_Init();
  TExaS_Init(0,0,&TExaS_LaunchPadLogicPB27PB26);

  // initialize game state
  State = STATE_HOME;
  GameLanguage = LANG_ENGLISH;
  Difficulty = DIFF_MEDIUM;
  UpdateDifficultyLED();
  Score = 0;
  Target = 0;
  TimeLeft = 0;
  StartWindow = DifficultyToWindow(Difficulty);
  ButtonsMail = 0;
  TickFlag = 0;
  LastButtons = 0;
  NeedRedraw = 1;

  // same timer style as Lab 7
  TimerG12_IntArm(2666666, 2); // 30 Hz

  __enable_irq();

  while(1){
    // same synchronization style as Lab 7
    Sensor.Sync();

    if(TickFlag){
      TickFlag = 0;
      if(GameOverDelay > 0){
        GameOverDelay--;
      }

      uint32_t nowButtons = ButtonsMail;
      uint32_t newPress = nowButtons & (~LastButtons);
      LastButtons = nowButtons;

      // get latest converted slidepot position from saved sample
      uint32_t position = Sensor.Distance();

      if(State == STATE_HOME){
        MalletVisible = 0;
        Difficulty_t newDiff = PositionToDifficulty(position);

        if(newDiff != Difficulty){
          Difficulty = newDiff;
          DrawHomeMenuText();   // only text changes
          UpdateDifficultyLED();
        }

        if(newPress & 0x02){ // language toggle
          if(GameLanguage == LANG_ENGLISH){
            GameLanguage = LANG_SPANISH;
          }else{
            GameLanguage = LANG_ENGLISH;
          }
          
          RestoreBackgroundRect(0, TITLE_Y, BACKGROUND_WIDTH, ETITLE_HEIGHT);
          DrawGameTitle();
          DrawHomeMenuText();   // only text changes
        }
        if(newPress & 0x01){ // A starts game
          Score = 0;
          StartWindow = DifficultyToWindow(Difficulty);
          TimeLeft = StartWindow;
          Target = Random(3);
          MoleY = MoleStartY;
          MoleDropping = 0;
          State = STATE_PLAYING;

          RestoreBackgroundRect(10, 139, 108, 70);
          DrawPlayDynamic();
        }
        else if(NeedRedraw){
          NeedRedraw = 0;
          DrawHomeScreen();
        }
      } else if(State == STATE_PLAYING) {

        if(TimeExpired && !MoleDropping){
          TimeExpired = 0;
          State = STATE_GAMEOVER;
          GameOverDelay = 10;
          NeedRedraw = 1;
        }

        if(State != STATE_PLAYING){
          continue;
        }
        
        if(MoleDropping){
          MoleY += DropStep;

          if(MalletVisible){
            MalletY += DropStep;   // move with mole
          }

          if((MoleY - (MOLE_HEIGHT - 1)) > HoleY){
            // erase old mole from its OLD lane before changing Target
            int16_t oldX;
            if(Target == 0){
              oldX = AX;
            } else if (Target == 1){
              oldX = BX;
            } else {
              oldX = CX;
            }
            RestoreBackgroundRect(oldX, PrevMoleY, MOLE_WIDTH, MOLE_HEIGHT);

            MoleDropping = 0;

            MalletVisible = 0;
            UpdateMallet();

            // now spawn next mole
            Target = Random(3);
            MoleY = MoleStartY;
            PrevMoleY = MoleStartY;
            TimeLeft = StartWindow;

            DrawTimerBar();
            UpdateScore();

            // draw the new mole in the new lane
            UpdateMole();
          }
        }
      
        if (NeedRedraw) {
          NeedRedraw = 0;
          DrawPlayScreen();
        } else {
          DrawTimerBar();
          if(MoleDropping){
            UpdateMole();
            UpdateMallet();
          }
        }

        if(newPress && !MoleDropping){
          uint32_t pressedTarget;

          if(newPress & 0x02){
            pressedTarget = 0;   // A
          }else if(newPress & 0x01){
            pressedTarget = 1;   // B
          }else if(newPress & 0x04){
            pressedTarget = 2;   // C
          }else{
            pressedTarget = 99;
          }

          if(pressedTarget == Target){
            Sound_Shoot();
            Score++;
            UpdateScore();

            //StartWindow = DifficultyToWindow(Difficulty);
            if(StartWindow > 10){
              StartWindow -= 2;
            }else{
              StartWindow = 10;
            }

            if(Target == 0){
              MalletX = AX - 17;
            }else if(Target == 1){
              MalletX = BX - 17;
            }else{
              MalletX = CX - 17;
            }

            MalletY = MoleY - 19;
            PrevMalletY = MalletY;
            MalletVisible = 1;

            MoleDropping = 1;
          } else {
            State = STATE_GAMEOVER;
            NeedRedraw = 1;
          }
        }
      }
      else if(State == STATE_GAMEOVER){
        if(NeedRedraw){
          NeedRedraw = 0;
          DrawGameoverScreen();
          Sound_Over();
        }

        if((GameOverDelay == 0) && (newPress & 0x01)){
          State = STATE_HOME;
          NeedRedraw = 1;
        }
      }
    }
  }
}

//testing ADC
int main6(void){
  __disable_irq();
  PLL_Init();
  LaunchPad_Init();
  ST7735_InitPrintf(INITR_BLACKTAB);
  ST7735_FillScreen(ST7735_BLACK);

  Sensor.Init();
  GameLanguage = LANG_ENGLISH;
  __enable_irq();

  while(1){
    uint32_t raw = Sensor.In();
    Difficulty_t diff = PositionToDifficulty(raw);

    ST7735_SetCursor(0,0);
    ST7735_OutString((char*)"Raw:       ");
    ST7735_SetCursor(0,1);
    ST7735_OutUDec(raw);
    ST7735_OutString((char*)"     ");

    ST7735_SetCursor(0,3);
    ST7735_OutString((char*)"Difficulty [Slidepot to change]:");
    ST7735_SetCursor(0,4);
    ST7735_OutString((char*)DifficultyString(GameLanguage,diff));
    ST7735_OutString((char*)"      ");

  }
}

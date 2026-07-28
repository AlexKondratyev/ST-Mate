/*
 * DriverLED.cpp
 *
 *  Created on: Nov 8, 2025
 *      Author: alex
 */

#include "DriverLED.h"
#include <math.h>
#include <memory.h>
#include "tim.h"

//brightness ~ current
#define BRIGHTNES(a) 53.23545*powf(a,3) - 46.50462*powf(a,2) + 128.0851*a - 9.06596

#define TIMER_FREQ 72.0

#define T0H 0.250
#define T1H 1.50
#define T0L 1.50
#define T1L 0.300

#define TRESET 300


uint16_t pos;
uint8_t mask = 0B10000000;
uint8_t lastbit;

long double period;
uint16_t lowCCR1, lowARR, highCCR1, highARR, tresetARR;

uint8_t *LED_data = nullptr;

DriverLED::DriverLED(FlashDriverInterface* flash)
{
	this->flash = flash;
	colorsArray = new RGB[LED_COUNT];
	LED_data = (uint8_t*)colorsArray;

	period = 1 / TIMER_FREQ;

	lowCCR1 = round(T0H / period);
	lowARR = round((T0H + T0L) / period);
	highCCR1 = round(T1H / period);
	highARR = round((T1H + T1L) / period);
	tresetARR = ceil(TRESET / period);

	RCC->APB1ENR |= RCC_APB1ENR_TIM4EN; //enable the timer4 clock
	TIM4->PSC = 0;   //set prescale to zero as timer has to go as fast as posible
	TIM4->CCMR1 = (TIM4->CCMR1 & ~(0b110<<4)) | (0b110<<4); //set PWM mode 110
	TIM4->CCR1 = 0; //set to zero so that the pin stay low until transmission
	TIM4->ARR = tresetARR; //set to timing for reset LEDs
	TIM4->CCER |= TIM_CCER_CC1E; //enable output to pin.
	TIM4->CR1 &= ~TIM_CR1_CEN; //Disable channel 1. This bit is used to start and stop transmission.
	TIM4->CR1 |= TIM_CR1_ARPE; //buffer ARR
	TIM4->CCMR1 |= TIM_CCMR1_OC1PE; //buffer CCR1
	TIM4->DIER &= ~TIM_DIER_UIE; // ensure we are not enabling interrupt flag to be generated this bit is used to start/stop transmission
	TIM4->CR1 |= TIM_CR1_CEN; //enable channel 1

	NVIC_EnableIRQ(TIM4_IRQn);

	animationPowerOn();
	loadLedSettings();
}

void DriverLED::animationPowerOn()
{
	const uint8_t maxBrightness = 100;
    uint8_t row, col, i;
    uint16_t ledIndex;

    for(i = 0; i < maxBrightness; i += 2) {
        fill(i, i, i);
        refresh();
        HAL_Delay(20);
    }

    for(i = 100; i > 0; i -= 2) {
        for(row = 0; row < 8; row++) {
            for(col = 0; col < 8; col++) {
                ledIndex = row * 8 + (7 - col);
                if((row + col) % 2 == 0) {
                    setPixel(ledIndex, i/3, i/3, i/3); // Fading blacks
                } else {
                    setPixel(ledIndex, maxBrightness, maxBrightness, maxBrightness); // Whites
                }
            }
        }
        refresh();
        HAL_Delay(20);
    }

    HAL_Delay(200);
    for(row = 0; row < 8; row++) {
        for(col = 0; col < 8; col++) {
            ledIndex = row * 8 + (7 - col);
            if((row + col) % 2 == 0) {
                setPixel(ledIndex, 0, 0, 0);
            } else {
                setPixel(ledIndex, maxBrightness, maxBrightness, maxBrightness);
            }
        }
    }
    fill(0, 0, 0);
    refresh();
    HAL_Delay(100);
}

void DriverLED::animationCheckmate(uint8_t winningSide)
{
    const int steps = 30;           // Количество шагов анимации
    const int delayMs = 50;         // Задержка между шагами

    // Определяем направление волн
    // winningSide: WHITE = 8, BLACK = 16
    // Белые сидят снизу (ряды 0-3), чёрные сверху (ряды 4-7)
    bool whiteWins = (winningSide == 8);

    for (int step = 0; step < steps; step++) {
        // Коэффициент прогресса: от 0 до 1
        float progress = (float)step / steps;

        // Зелёная волна от победителя
        // Если белые выиграли - волна идёт снизу вверх (от ряда 0 к центру)
        // Если чёрные - сверху вниз (от ряда 7 к центру)
        for (int row = 0; row < 8; row++) {
            for (int col = 0; col < 8; col++) {
                int ledIndex = row * 8 + (7 - col);

                // Расстояние от победителя (0 - ближе к победителю, 7 - дальше)
                int distFromWinner;
                if (whiteWins) {
                    distFromWinner = row; // 0 = низ (победитель), 7 = верх
                } else {
                    distFromWinner = 7 - row; // 0 = верх (победитель), 7 = низ
                }

                // Нормализуем расстояние в процентах
                float distNorm = distFromWinner / 7.0f;

                // Вычисляем фазу волны: волна идёт от победителя со скоростью progress
                float wavePos = progress * 2.0f; // Волна проходит за 0.5 steps
                float greenIntensity = 0;
                float redIntensity = 0;

                // Зелёная волна: идёт от победителя к центру
                if (distNorm <= wavePos && distNorm <= 1.0f) {
                    // Зелёная волна яркая только пока не дошла до центра
                    float localProgress = distNorm / (wavePos + 0.01f);
                    greenIntensity = (1.0f - localProgress) * 100.0f * (1.0f - distNorm * 0.5f);
                    greenIntensity = fmax(0, greenIntensity);
                }

                // Красная волна: идёт от проигравшего к центру
                float redDistNorm = 1.0f - distNorm; // Расстояние от проигравшего
                float redWavePos = progress * 2.0f;
                if (redDistNorm <= redWavePos && redDistNorm <= 1.0f && step < steps * 0.6f) {
                    // Красная волна затухает быстрее, чтобы зелёная её выдавила
                    float attenuation = 1.0f - (float)step / (steps * 0.7f);
                    float localProgress = redDistNorm / (redWavePos + 0.01f);
                    redIntensity = (1.0f - localProgress) * 80.0f * attenuation;
                    redIntensity = fmax(0, redIntensity);
                }

                // В центре зелёная выдавливает красную
                if (distNorm >= 0.3f && distNorm <= 0.7f) {
                    // Центральная зона: зелёная доминирует
                    float centerFactor = 1.0f - fabs(distNorm - 0.5f) * 4.0f;
                    redIntensity *= (1.0f - centerFactor * 0.8f);
                    greenIntensity += centerFactor * 20.0f * (progress > 0.3f ? 1.0f : progress / 0.3f);
                }

                // Ограничиваем значения
                greenIntensity = fmin(100, fmax(0, greenIntensity));
                redIntensity = fmin(100, fmax(0, redIntensity));

                // Проверяем, есть ли фигура на этой клетке для дополнительного эффекта
                // Если есть - делаем ярче
                if (greenIntensity > 1 || redIntensity > 1) {
                    uint8_t r = (uint8_t)redIntensity;
                    uint8_t g = (uint8_t)greenIntensity;
                    uint8_t b = 0;
                    setPixel(ledIndex, r, g, b);
                } else {
                    setPixel(ledIndex, 0, 0, 0);
                }
            }
        }

        refresh();
        HAL_Delay(delayMs);
    }

    // Финальный эффект: зелёная волна заполняет всю доску, а красная полностью исчезает
    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            int ledIndex = row * 8 + (7 - col);
            if (whiteWins) {
                // Белые выиграли - вся доска зелёная
                setPixel(ledIndex, 0, 80, 0);
            } else {
                setPixel(ledIndex, 0, 80, 0);
            }
        }
    }
    refresh();
    HAL_Delay(500);

    // Постепенное затухание до чёрного
    for (int fade = 80; fade > 0; fade -= 5) {
        for (int row = 0; row < 8; row++) {
            for (int col = 0; col < 8; col++) {
                int ledIndex = row * 8 + (7 - col);
                setPixel(ledIndex, 0, fade, 0);
            }
        }
        refresh();
        HAL_Delay(30);
    }

    // Выключаем всё
    fill(0, 0, 0);
    refresh();
}

DriverLED::~DriverLED()
{
	delete[] colorsArray;
}

uint8_t DriverLED::getBrightness() const
{
	return brightness;
}

void DriverLED::setBrightness(uint8_t brightness)
{
	if (brightness > 100) return;
	this->brightness = brightness;
}

void DriverLED::clear()
{
	for (int i = 0; i < LED_COUNT; i++)
	{
		this->setPixel(i, 0, 0, 0);
	}
}

void DriverLED::fill(uint8_t r, uint8_t g, uint8_t b)
{
	for (int i = 0; i < LED_COUNT; i++)
	{
		this->setPixel(i, r, g, b);
	}
}

void DriverLED::setPixel(uint16_t diodeId, uint8_t r, uint8_t g, uint8_t b)
{
	colorsArray[diodeId].red = r * this->brightness / 200;
	colorsArray[diodeId].green = g * this->brightness / 200;
	colorsArray[diodeId].bule = b * this->brightness / 200;
}

void DriverLED::refresh()
{
	pos = 0; //set the interupt to start at first byte
	lastbit = 0;
	mask = 0B10000000; //set the interupt to start at second bit

	TIM4->SR &= ~TIM_SR_UIF; // clear UIF flag
	TIM4->DIER |= TIM_DIER_UIE; //enable interupt flag to be generated to start transmission
	while (pos < LED_COUNT*sizeof(RGB)) { __NOP(); } // wait end of update
}

extern "C"
{
void TIM4_IRQHandler_Custom()
{
	TIM4->SR &= ~TIM_SR_UIF; // clear UIF flag
	if (pos < LED_COUNT*sizeof(RGB))
	{
		if (LED_data[pos] & mask)
		{
			TIM4->CCR1 = highCCR1;
			TIM4->ARR = highARR;
		}
		else
		{
			TIM4->CCR1 = lowCCR1;
			TIM4->ARR = lowARR;
		}
		if (mask == 1)
		{
			mask = 0B10000000;
			pos += 1;
		}
		else
			mask = mask >> 1;
	}
	else
	{
		TIM4->CCR1 = 0; //set to zero so that pin stays low
		TIM4->ARR = tresetARR; //set to timing for reset LEDs
		TIM4->DIER &= ~TIM_DIER_UIE; //disable interrupt flag to end transmission.
	}
}

}

void DriverLED::message(const std::string &message)
{
	// get brightness
	if (message.find("BRIGHT?") != std::string::npos)
	{
		printf("Brightness:%d\n",this->brightness);
	}
	// set brightness
	if (message.find("BRIGHT:") != std::string::npos)
	{
		int param = 0;
	    if (sscanf(message.c_str(), "BRIGHT:%d", &param) == 1)
	    {
	    	if (param >= 0 && param <= 100)
	    	{
				setBrightness(param);
				saveLedSettings();
				printf("Brightness set:%d\n",param);
	    	}
	    }
	}
}

void DriverLED::setFieldHighlight(int index, unsigned char r, unsigned char g, unsigned char b)
{
	this->setPixel(index, r, g, b);
}

void DriverLED::clearHighlight()
{
	clear();
}

void DriverLED::loadLedSettings() {
	if(flash->isInit())
	{
		uint8_t bright = 30;
		flash->read(512, &bright, sizeof(bright));
		setBrightness(bright);
	}
}

void DriverLED::saveLedSettings() {
	if(flash->isInit())
	{
		flash->write(512, (uint8_t*)&this->brightness, sizeof(this->brightness));
	}
}

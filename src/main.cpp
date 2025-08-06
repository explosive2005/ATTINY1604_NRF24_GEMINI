#include <Arduino.h>
#include <megaTinyCore.h>
#include <RF24.h>
#include <Adafruit_Sensor.h>
#include <DHT.h>
#include <avr\sleep.h>
// #include <avr/wdt.h>
#include <avr/io.h>

#define SENSORID 2

#define DEBUG -1

#define awakeVoltage 4150

/*
   sleep interval is 32 seconds
   30 minutes is 1800 seconds
   1800 s / 32 s = 56.25 or 57
   total sleep time is 30.4 minutes
   RTC must be divided by 32 for 1.024kHz
   PIT must be 32768 cycles
*/

#if DEBUG >= 0

uint8_t freq = RTC_CLKSEL_INT32K_gc;

uint8_t SLEEPTIME = 1;

#else

uint8_t freq = RTC_CLKSEL_INT1K_gc;

uint8_t SLEEPTIME = 57;

#endif

#define sendVoltage 415

void rtcInt(void);

RF24 radio(3, 0);

DHT dht(5, DHT22);

const uint64_t pipes[6] = {0xF0F0F0F0E1LL, 0xF0F0F0F0E2LL, 0xF0F0F0F0E3LL,
                           0xF0F0F0F0E4LL, 0xF0F0F0F0E5LL, 0xF0F0F0F0E6LL};

uint64_t sleepTime = 0;

boolean fullyCharged = true;

struct data
{
  uint16_t humidity;
  uint16_t temp;
  uint16_t batteryVoltage;
  uint8_t sensorID;
};

data sensorData;

void radioSetup()
{
  radio.begin();

  radio.setChannel(101);

  radio.setDataRate(RF24_250KBPS);

  radio.setRetries(15, 15);

  radio.setPALevel(RF24_PA_MAX);

  radio.openWritingPipe(pipes[2]);

  radio.stopListening();
}

void rtcInit(void)
{

  while (RTC.STATUS > 0)
  {
    ;
  }

  // RTC.CLKSEL = RTC_CLKSEL_INT1K_gc;

  RTC.CLKSEL = freq;

  RTC.PITINTCTRL = RTC_PI_bm;

  RTC.PITCTRLA = RTC_PERIOD_CYC32768_gc | RTC_PITEN_bm;
}

ISR(RTC_PIT_vect)
{
  RTC.PITINTFLAGS = RTC_PI_bm;
}

void sleepinit(void)
{
  SLPCTRL.CTRLA |= SLPCTRL_SMODE_PDOWN_gc;
  SLPCTRL.CTRLA |= SLPCTRL_SEN_bm;
}

void ADCInit(void)
{

  ADC0.CTRLA = ADC_ENABLE_bm;
  ADC0.MUXPOS = ADC_MUXPOS_AIN6_gc;
  ADC0.COMMAND = ADC_STCONV_bm;

  // while(ADC0_R)
}

void wdt_enable()
{
  _PROTECTED_WRITE(WDT.CTRLA, WDT_PERIOD_8KCLK_gc); // no window, 8 seconds
}

void wdt_reset()
{
  __asm__ __volatile__("wdr" ::);
}

void wdt_disable()
{
  _PROTECTED_WRITE(WDT.CTRLA, 0);
}

void setup()
{

  if (SENSORID >= 2)
  {
    pinMode(1, OUTPUT);
    digitalWrite(1, HIGH);
  }

  wdt_enable();

  rtcInit();

  sleepinit();

  // ADCSetup();

  sei();

  dht.begin();

  radioSetup();

  wdt_reset();
}

void loop()
{
  // put your main code here, to run repeatedly:

  int supplyVoltage = readSupplyVoltage();

  sleepTime = 0;

  radio.powerDown();

  digitalWrite(1, LOW);

  // ADC0.CTRLA = 0;

  wdt_disable();

  if (readSupplyVoltage() > awakeVoltage)
  {
    sleep_cpu();
  }
  else
  {
    while (sleepTime < SLEEPTIME)
    {
      sleep_cpu();
      sleepTime++;
    }
  }

  wdt_enable();

  // delay(2000);

  digitalWrite(1, HIGH);

  delay(2000);

  radio.powerUp();

  radioSetup();

  dht.begin();

  uint16_t voltage = readSupplyVoltage();

  sensorData.humidity = dht.readHumidity() * 100;

  sensorData.temp = dht.readTemperature(true) * 100;

  sensorData.batteryVoltage = voltage;

  sensorData.sensorID = SENSORID;

  radio.write(&sensorData, sizeof(sensorData));

  wdt_reset();
}
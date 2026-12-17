// SD NOTES ( Pico version v4 with crazyT )
// This version has both buttons enabled and also I put in the first led.
// NOTE: you will need to add your own analogWrite command to control the second led
// To figure out how to use this, check out the fading sketch.
// Bee_Gees_-_More_Than_A_Woman.mid file converted.
// Melody4 is the vocal. Melody6 is the drums.
// The notes and melodies are contained in the notes.h file,  tracks.h files
// attached as tabs
// That there is a MelodyX_length var for each Array
// i.e. static const uint16_t Melody1_Length = sizeof( Melody1 ) / sizeof(uint16_t);

#include "notes.h"
#include "tracks.h"
#include <avr/pgmspace.h>

byte sbbtnPin = 20;  // standby switch ( turns it on and off)
byte togbtnPin = 2;
byte mombtnPin = 6;
byte mombtnPin2 = 7;
byte speakerPin = 9;

byte ledStatusPin1 = 15; 
byte ledStatusPin2 = 16; 

byte sbbtnState = 0;
byte togbtnState = 0;
byte mombtnState = 0;
byte mombtnState2 = 0;

const int analogInPinPC = A0;  // ADC0 Analog input pin that the Photocell is attached to Hpin 31
int sensorPhc = 0;            // raw value
int outputPhc = 0;            // mapped value

const int analogInPinPot = A2;  // ADC2 Analog input pin for pot  Hpin 34 for update speed
int sensorPot = 0;              //
int outputPot = 0;
byte oct = 3;


uint8_t tempoToPlay  = 5;
uint16_t MelodyACount = 0;
uint16_t MelodyBCount = 0;
boolean Pong = false;

uint8_t crazyT  = 1;

void setup()  {
  Serial.begin(9600);

  pinMode(sbbtnPin, INPUT_PULLUP);
  pinMode(togbtnPin,INPUT_PULLUP);
  pinMode(mombtnPin, INPUT_PULLUP);
  pinMode(mombtnPin2, INPUT_PULLUP);

  pinMode(ledStatusPin1, OUTPUT);
  pinMode(ledStatusPin2, OUTPUT);
}

void loop() {
 // Serial.println(millis()/1000);
  sloop();
}


void sloop() {

   // read the digital inputs
  sbbtnState = digitalRead(sbbtnPin);
  togbtnState = digitalRead(togbtnPin);
  mombtnState = digitalRead(mombtnPin);
  mombtnState2 = digitalRead(mombtnPin2);


  // read the analog inputs
  sensorPhc = analogRead(analogInPinPC);  //  photocell read
  sensorPot = analogRead(analogInPinPot);  // Pot read

    // map it to duration of each note for the melody player ( 0/ short  - 100 /long
    outputPhc = map(constrain(sensorPhc, 20, 923), 20, 923, 0, 100); // photocell
       // !! temp hard value
   // outputPhc = 30;

  //take this form to control the pitch or transposition
  // you might want to reverse the values so the led fades works relative to tempo
  //the low is less 1/4 ( .25) the high is 3x up

  // map it to tempo for the melody player ( 0/ fast  - 15 /slow
   outputPot = map(constrain(sensorPot, 3, 1023), 3, 1023, 1, 15);  // the pot
   
   // !! temp hard value
   //outputPot  = 4;



  crazyT = 3;
  if (mombtnState == LOW) {
    crazyT = random(1, 4);
  }
  if (mombtnState2 == LOW) {
    crazyT = 4;
  }

  if (sbbtnState == LOW) {
    if (togbtnState == LOW) {
      play_Next_Melody_Data(Melody4, Melody4_Length, outputPot, outputPhc, MelodyACount);
    } else {
      play_Next_Melody_Data(Melody6, Melody6_Length, outputPot, outputPhc, MelodyBCount);
    }
    digitalWrite(ledStatusPin1, !digitalRead(ledStatusPin1));
    analogWrite(ledStatusPin2, outputPot);
  } else {
    noTone(speakerPin);
    analogWrite(ledStatusPin1, 0);
    analogWrite(ledStatusPin2, 0);
    digitalWrite(ledStatusPin1, false);
    digitalWrite(ledStatusPin2, false);
  }


}



void play_Next_Melody_Data(const uint16_t MelodyData[], const uint16_t MelodyLength, 
const uint8_t tempo,const uint16_t dura, uint16_t &MelodyCount ) {

  // 8th Octave Frequencies C8 to B8, lower octaves are calculated from this
  static const uint16_t Freq8[] PROGMEM = { 4186 , 4435 , 4699  , 4978 , 5274 , 5588 , 5920 , 6272 , 6645 , 7040 , 7459 , 7902 };

  // Grab the next note and play a note or a rest
  uint16_t data = pgm_read_word((uint16_t *)&MelodyData[ MelodyCount ]);

  if ((data & 0xF) == 0xF)
  {
    noTone(speakerPin);
    
    
  }
  else
  {
    uint16_t Freq = pgm_read_word(&Freq8[data & 0xF]) / ( 1 << (8 - (data >> 4 & 0xF)) );
    tone(speakerPin, Freq * crazyT,dura*2);
  }
 Serial.println(tempo);
  int16_t Duration = data >> 8;
  while (Duration--) delay(tempo);

  MelodyCount++;

  if   (MelodyCount >= MelodyLength) {
    MelodyCount = 0;
  }

}


void play_PingPongSpNext_Melody_Data(const uint16_t MelodyData[], const uint16_t MelodyLength, 
const uint8_t tempo,const uint16_t dura, uint16_t &MelodyCount) {

  // 8th Octave Frequencies C8 to B8, lower octaves are calculated from this
  static const uint16_t Freq8[] PROGMEM = { 4186 , 4435 , 4699  , 4978 , 5274 , 5588 , 5920 , 6272 , 6645 , 7040 , 7459 , 7902 };

  // Grab the next note and play a note or a rest
  uint16_t data = pgm_read_word((uint16_t *)&MelodyData[ MelodyCount ]);

  if ((data & 0xF) == 0xF)
  {

   // I removed the noTone as the next Tone command will disble the previous
  if ( Pong )  { 
   noTone(speakerPin);  
  } else {
 //  noTone(speakPin2);
  }
   }
  else
  {
    uint16_t Freq = pgm_read_word(&Freq8[data & 0xF]) / ( 1 << (8 - (data >> 4 & 0xF)) );
   // this will bounce between the 2 speakers
   if ( Pong )  { 
    tone(speakerPin, Freq);  
   } else {
  //   tone(speakerPin2, Freq);
   }
    Pong = !Pong;
    
  }

  int16_t Duration = data >> 8;
  while (Duration--) delay(tempo);

  MelodyCount++;

  if   (MelodyCount >= MelodyLength) {
    MelodyCount = 0;
  }

}

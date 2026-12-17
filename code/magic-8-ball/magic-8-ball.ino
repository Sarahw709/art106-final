#include "FastIMU.h"
#include <Wire.h>
#define IMU_ADDRESS 0x68    //Change to the address of the IMU
#define PERFORM_CALIBRATION //Comment to disable startup calibration
BMI160 IMU;

calData calib = { 0 };  //Calibration data
AccelData accelData;    //Sensor data
GyroData gyroData;
MagData magData;

// globals for imu
int accelXi = 0;
int accelYi = 0;
int accelZi = 0;
int gyroXi = 0;
int gyroYi = 0;
int gyroZi = 0;
 
int mapx = 0;
int mapy = 0;

#include <Adafruit_NeoPixel.h>
// Which pin on the Arduino is connected to the NeoPixels?
#define PIN   22 // On Trinket or Gemma, suggest changing this to 1
// How many NeoPixels are attached to the Arduino?
#define NUMPIXELS 3 // Popular NeoPixel ring size
Adafruit_NeoPixel pixels(NUMPIXELS, PIN, NEO_GRB + NEO_KHZ800);
#define DELAYVAL 50

// WWZMDiB MAX4466. VCC is Pico pin 36 (3V3). GND is already connected.
// OUT is GP26 / ADC0 / header pin 31.
const int micPin = A0;
// Tester lights at mapx/mapy above 22, which a small tilt already crosses.
// 100 ignores that tilt. A handheld shake still drives the map past it.
const int SHAKE_MAP = 100;
// 12-bit counts from a slow baseline near 2050. Quiet peaks reach
// about 630, so those stay dark. A peak past 800 counts.
const int MIC_RISE = 800;
const int MIC_IDLE = 150;
const unsigned long QUIET_HOLD_MS = 1000;
const unsigned long THINK_MS = 1500;
const unsigned long ANSWER_MS = 1000;
// Beat It writes no amp, mute, or transistor pin before tone().
// Before the first tone it only sets these modes.
byte speakerPin = 10;
byte sbbtnPin = 20;
byte togbtnPin = 2;
byte mombtnPin = 6;
byte mombtnPin2 = 7;
byte ledStatusPin1 = 15;
byte ledStatusPin2 = 16;
const unsigned int YES_HZ = 988;
const unsigned int NO_HZ = 247;

int micRaw = 0;
int micBase = 0;
int micDiff = 0;





void setup() {
  pinMode(sbbtnPin, INPUT_PULLUP);
  pinMode(togbtnPin, INPUT_PULLUP);
  pinMode(mombtnPin, INPUT_PULLUP);
  pinMode(mombtnPin2, INPUT_PULLUP);
  pinMode(ledStatusPin1, OUTPUT);
  pinMode(ledStatusPin2, OUTPUT);
  tone(speakerPin, 988);
  delay(1000);
  noTone(speakerPin);
  Wire.begin();
  pixels.begin();
  Serial.begin(9600);

  // this is the wrapper code for the imu start and calibration 
  // see the code below for calibration sequence.
 imu_setup(); 
 pixels.clear(); // Set all pixel colors to 'off'
  noTone(speakerPin);
  analogReadResolution(12);
}

void loop() {

  noTone(speakerPin);
  IMU.update();
  IMU.getAccel(&accelData);
 
  //printForMonitor();
  //printForPlotter();

 ////////////////// simple imu accels to led strip test
  accelXY_to_serialLed();
   /////////////// end

  delay(150);
}

int micDeviation() {
  static int baseline = -1;
  if (baseline < 0) {
    long sum = 0;
    for (int i = 0; i < 32; i++) {
      int sample = analogRead(micPin);
      sum += sample;
      micRaw = sample;
    }
    baseline = (int)(sum / 32);
  }
  int peak = 0;
  long quietSum = 0;
  int quietCount = 0;
  for (int i = 0; i < 24; i++) {
    int sample = analogRead(micPin);
    int dev = sample - baseline;
    if (dev < 0) {
      dev = -dev;
    }
    if (dev > peak) {
      peak = dev;
      micRaw = sample;
    }
    // Only the tiny jitter around 2200 moves the baseline.
    if (dev <= MIC_IDLE) {
      quietSum += sample;
      quietCount++;
    }
  }
  if (quietCount > 0) {
    int quiet = (int)(quietSum / quietCount);
    baseline = (baseline * 15 + quiet) / 16;
  }
  micBase = baseline;
  micDiff = peak;
  return peak;
}

void accelXY_to_serialLed() {
   
   // scaling the imus to useful number to use with ledsl
   accelXi = accelData.accelX * 100;
   accelYi = accelData.accelY * 100;
   
   /*
    accelZi = accelData.accelZ * 100;  // optional use of Z
     // optional use of gyros
    gyroXi = gyroData.gyroX; 
    gyroYi = gyroData.gyroY;
    gyroZi = gyroData.gyroZ;
    */


   int ax = abs(accelXi);
   int ay = abs(accelYi);
   mapx = map(ax,0,70,0,160);
   mapy = map(ay,0,140,0,160);

  int micDev = micDeviation();
  bool shakeNow = (mapx > SHAKE_MAP) || (mapy > SHAKE_MAP);
  static int micDevMax = 0;
  if (micDev > micDevMax) {
    micDevMax = micDev;
  }
  unsigned long now = millis();
  bool loud = micDev > MIC_RISE;

  static unsigned long lastLog = 0;
  bool logNow = (now - lastLog >= 1000);
  if (logNow) {
    lastLog = now;
    Serial.print("mic ");
    Serial.print(micRaw);
    Serial.print(" baseline ");
    Serial.print(micBase);
    Serial.print(" micDev ");
    Serial.print(micDevMax);
    Serial.println(micDevMax > MIC_RISE ? " voice" : " quiet");
  }

  // 0 idle, 1 wait for a quiet second, 2 think, 3 answer.
  static int phase = 0;
  static bool yes = false;
  static bool quietRun = false;
  static unsigned long quietSince = 0;
  static unsigned long phaseStart = 0;
  bool lit = false;
  uint32_t color = 0;

  if (phase == 0) {
    if (shakeNow && loud) {
      yes = random(2) == 1;
      phase = 1;
      quietRun = false;
    }
  } else if (phase == 1) {
    if (loud) {
      quietRun = false;
    } else if (!quietRun) {
      quietRun = true;
      quietSince = now;
    } else if (now - quietSince >= QUIET_HOLD_MS) {
      phase = 2;
      phaseStart = now;
    }
  } else if (phase == 2) {
    if (loud) {
      phase = 1;
      quietRun = false;
    } else if (now - phaseStart >= THINK_MS) {
      phase = 3;
      phaseStart = now;
    } else {
      unsigned long into = (now - phaseStart) % 750;
      int rise = (into < 375) ? (int)into : (int)(750 - into);
      int level = 8 + rise / 14;
      color = pixels.Color(level, level, level);
      lit = true;
    }
  }

  if (phase == 3) {
    pixels.clear();
    pixels.show();
    tone(speakerPin, yes ? YES_HZ : NO_HZ);
    delay(ANSWER_MS);
    noTone(speakerPin);
    color = yes ? pixels.Color(0, 160, 0) : pixels.Color(160, 0, 0);
    phase = 4;
    phaseStart = millis();
  }

  if (phase == 4) {
    if (millis() - phaseStart >= ANSWER_MS) {
      phase = 0;
    } else {
      color = yes ? pixels.Color(0, 160, 0) : pixels.Color(160, 0, 0);
      lit = true;
    }
  }

  noTone(speakerPin);
  if (lit) {
    for (int i = 0; i < NUMPIXELS; i++) pixels.setPixelColor(i, color);
    pixels.show();
  } else {
    pixels.clear();
    pixels.show();
  }

  if (logNow) {
    micDevMax = 0;
  }

 
}

void printForMonitor() {

  Serial.print("ax-  ");
  Serial.print(accelData.accelX);
 
  Serial.print("\t");
  Serial.print(" ay-  ");
  Serial.print(accelData.accelY);
 
  Serial.print("\t");
  Serial.print(" az-  ");
  Serial.print(accelData.accelZ);
  Serial.print("\t");

  IMU.getGyro(&gyroData);
  Serial.print(" gx-  ");
  Serial.print(gyroData.gyroX);
  Serial.print("\t");
  Serial.print(" gy-  ");
  Serial.print(gyroData.gyroY);
  Serial.print("\t");
  Serial.print(" gz-  ");
  Serial.print(gyroData.gyroZ);
  Serial.print("\t");
  Serial.print(" t-  ");
	Serial.println(IMU.getTemp());
  
}


void printForPlotter() {

  Serial.print(accelData.accelX);
  Serial.print("\t");
  Serial.print(accelData.accelY);
  Serial.print("\t");
  Serial.print(accelData.accelZ);
  Serial.print("\t");

  IMU.getGyro(&gyroData);
  Serial.print(gyroData.gyroX);
  Serial.print("\t");
  Serial.print(gyroData.gyroY);
  Serial.print("\t");
  Serial.print(gyroData.gyroZ);
	Serial.print("\t");
	Serial.println(IMU.getTemp());
  Serial.println();



}



void imu_setup() {

  Wire.setClock(400000); //400khz clock
 
  while (!Serial) {
    ;
  }

  int err = IMU.init(calib, IMU_ADDRESS);
  if (err != 0) {
    Serial.print("Error initializing IMU: ");
    Serial.println(err);
    while (true) {
      ;
    }
  }
  
#ifdef PERFORM_CALIBRATION

imu_calib();
 
#endif

  //err = IMU.setGyroRange(500);      //USE THESE TO SET THE RANGE, IF AN INVALID RANGE IS SET IT WILL RETURN -1
  //err = IMU.setAccelRange(2);       //THESE TWO SET THE GYRO RANGE TO ±500 DPS AND THE ACCELEROMETER RANGE TO ±2g
  
  if (err != 0) {
    Serial.print("Error Setting range: ");
    Serial.println(err);
    while (true) {
      ;
    }
  }

}


void imu_calib() {

 Serial.println("FastIMU calibration & data example");
  if (IMU.hasMagnetometer()) {
    delay(100);
    Serial.println("Move IMU in figure 8 pattern until done.");
    delay(300);
    IMU.calibrateMag(&calib);
    Serial.println("Magnetic calibration done!");
  }
  else {
    delay(500);
  }

  delay(500);
  Serial.println("Keep IMU level.");
  delay(500);
  IMU.calibrateAccelGyro(&calib);
  Serial.println("Calibration done!");
  Serial.println("Accel biases X/Y/Z: ");
  Serial.print(calib.accelBias[0]);
  Serial.print(", ");
  Serial.print(calib.accelBias[1]);
  Serial.print(", ");
  Serial.println(calib.accelBias[2]);
  Serial.println("Gyro biases X/Y/Z: ");
  Serial.print(calib.gyroBias[0]);
  Serial.print(", ");
  Serial.print(calib.gyroBias[1]);
  Serial.print(", ");
  Serial.println(calib.gyroBias[2]);
  if (IMU.hasMagnetometer()) {
    Serial.println("Mag biases X/Y/Z: ");
    Serial.print(calib.magBias[0]);
    Serial.print(", ");
    Serial.print(calib.magBias[1]);
    Serial.print(", ");
    Serial.println(calib.magBias[2]);
    Serial.println("Mag Scale X/Y/Z: ");
    Serial.print(calib.magScale[0]);
    Serial.print(", ");
    Serial.print(calib.magScale[1]);
    Serial.print(", ");
    Serial.println(calib.magScale[2]);
  }
  delay(500);
  IMU.init(calib, IMU_ADDRESS);

}




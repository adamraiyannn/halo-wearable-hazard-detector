#include <HardwareSerial.h>
#include <AudioOutputI2S.h>
#include <AudioGeneratorMP3.h>
#include <AudioFileSourcePROGMEM.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

// Header files for your MP3s
#include "assets/audios/wall.h"
#include "assets/audios/dropoff.h"
#include "assets/audios/obstacle.h"
#include "assets/audios/head.h"
#include "assets/audios/overhead.h"

// I2S Amplifier Pins (MAX98357A)
#define I2S_DOUT D1   
#define I2S_BCLK D2   
#define I2S_LRC  D3   

// LiDAR UART Pins
#define LIDAR_DOWN_RX D7   
#define LIDAR_DOWN_TX D6   
#define LIDAR_UP_RX   D9   
#define LIDAR_UP_TX   D10  

HardwareSerial lidarDown(1);
HardwareSerial lidarUp(2);

// Audio Objects
AudioOutputI2S *out = NULL;
AudioGeneratorMP3 *mp3 = NULL;
AudioFileSourcePROGMEM *file = NULL;

// BLE Setup
BLEServer *pServer = NULL;
BLECharacteristic * pTxCharacteristic;
BLECharacteristic * pRxCharacteristic;
bool deviceConnected = false;
bool oldDeviceConnected = false;

#define SERVICE_UUID           "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define CHARACTERISTIC_UUID_TX "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"
#define CHARACTERISTIC_UUID_RX "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"

// SYSTEM CONFIGURATION
int printIntervalMs = 50;        
const int sensorIntervalMs = 50;  
float SMOOTHING_FACTOR = 0.15; 
int MEMORY_BUFFER_ENABLED = 1;    
float MOUNT_HEIGHT_CM = 130.0;    
float HEAD_CLEARANCE_CM = 40.0;   
float FIXED_ANGLE_UP_DEG = 45.0;  
float FIXED_ANGLE_DOWN_DEG = 45.0;     
int TRACKING_MODE = 1;           
unsigned long ADAPT_DELAY_MS = 5000; 

float MIN_HEIGHT_CM = 50.0;
float MAX_HEIGHT_CM = 200.0;

const float HAZARD_VERTICAL_CM = 15.0;  
const float UPWARD_WARNING_CM = 150.0;  
const float FRONTAL_BLOCK_CM = 150.0;   

float ANGLE_DOWN_RAD, ANGLE_UP_RAD, EXPECTED_DOWN_DIST, DOWN_VARIANCE, CRITICAL_FACE_DIST; 
unsigned long lastPrintTime = 0, lastSensorTime = 0;

float emaDownDist = -1.0, emaUpDist = -1.0;
int downDebounce = 0;
int overheadAudioDebounce = 0; 
float lastStableDist = -1.0;
unsigned long stableStartTime = 0;
float lastPrintDownDist = -1.0; 
float safeGroundDist = -1.0; 

// Audio Filter Variables
String lastPlayedAlert = "";
unsigned long lastPlayedTime = 0;
unsigned long audioTimeoutMs = 2000; 
unsigned long wallTimeoutMs = 3000;
unsigned long wallStartTime = 0;
bool wallActive = false;
bool isMuted = false;

// BLE Optimization Variables
int lastSentUpDist = -999;
int lastSentDownDist = -999;
int lastSentUpMsgId = -1;
int lastSentDownMsgId = -1;
unsigned long lastBleSendTime = 0;

// DUAL CORE AUDIO VARIABLES
const unsigned char* targetAudioData = NULL;
size_t targetAudioLen = 0;
volatile bool playNewAudio = false;

void recalculateMath() {
    ANGLE_DOWN_RAD = FIXED_ANGLE_DOWN_DEG * (PI / 180.0);
    ANGLE_UP_RAD = FIXED_ANGLE_UP_DEG * (PI / 180.0);
    EXPECTED_DOWN_DIST = MOUNT_HEIGHT_CM / sin(ANGLE_DOWN_RAD);
    DOWN_VARIANCE = HAZARD_VERTICAL_CM / sin(ANGLE_DOWN_RAD);
    CRITICAL_FACE_DIST = HEAD_CLEARANCE_CM / sin(ANGLE_UP_RAD);
}

void playAlert(const unsigned char* data, size_t len) {
    targetAudioData = data;
    targetAudioLen = len;
    playNewAudio = true; 
}

// CORE 0 TASK: Heavy MP3 Decoding
void audioTaskCode(void * pvParameters) {
  out = new AudioOutputI2S();
  out->SetPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
  out->SetGain(2); 
  mp3 = new AudioGeneratorMP3();

  for(;;) {
    if (playNewAudio) {
        if (mp3->isRunning()) { mp3->stop(); }
        if (file != NULL) { delete file; file = NULL; }
        file = new AudioFileSourcePROGMEM(targetAudioData, targetAudioLen);
        mp3->begin(file, out);
        playNewAudio = false;
    }
    if (mp3->isRunning()) {
        if (!mp3->loop()) { 
            mp3->stop(); 
            if (file != NULL) { delete file; file = NULL; }
        }
    }
    vTaskDelay(2 / portTICK_PERIOD_MS);
  }
}

class MyServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) { deviceConnected = true; };
    void onDisconnect(BLEServer* pServer) { deviceConnected = false; }
};

class MyCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pCharacteristic) {
      String payload = pCharacteristic->getValue().c_str();
      if (payload.length() > 0) {
        if (payload == "CMD:CAL") {
            if (emaDownDist > 50 && emaDownDist < 400) { 
                float calculatedHeight = emaDownDist * sin(FIXED_ANGLE_DOWN_DEG * (PI / 180.0));
                if(calculatedHeight >= MIN_HEIGHT_CM && calculatedHeight <= MAX_HEIGHT_CM) {
                    MOUNT_HEIGHT_CM = calculatedHeight;
                    recalculateMath();
                }
            }
        }
        else if(payload.startsWith("CMD:MUTE:")) {
            isMuted = payload.substring(9).toInt() == 1;
        }
        else if(payload.startsWith("CFG:")) {
           payload.remove(0, 4); 
           int i1 = payload.indexOf(','); int i2 = payload.indexOf(',', i1+1);
           int i3 = payload.indexOf(',', i2+1); int i4 = payload.indexOf(',', i3+1);
           int i5 = payload.indexOf(',', i4+1); int i6 = payload.indexOf(',', i5+1);
           int i7 = payload.indexOf(',', i6+1); int i8 = payload.indexOf(',', i7+1);
           int i9 = payload.indexOf(',', i8+1); int i10 = payload.indexOf(',', i9+1);
           int i11 = payload.indexOf(',', i10+1);

           if(i1 > 0 && i11 > 0) {
              printIntervalMs = payload.substring(0, i1).toInt();
              SMOOTHING_FACTOR = payload.substring(i1+1, i2).toFloat();
              MEMORY_BUFFER_ENABLED = payload.substring(i2+1, i3).toInt(); 
              HEAD_CLEARANCE_CM = payload.substring(i3+1, i4).toFloat();
              FIXED_ANGLE_UP_DEG = payload.substring(i4+1, i5).toFloat();
              FIXED_ANGLE_DOWN_DEG = payload.substring(i5+1, i6).toFloat();
              TRACKING_MODE = payload.substring(i6+1, i7).toInt();
              ADAPT_DELAY_MS = payload.substring(i7+1, i8).toInt() * 1000; 
              MIN_HEIGHT_CM = payload.substring(i8+1, i9).toFloat() * 100.0;
              MAX_HEIGHT_CM = payload.substring(i9+1, i10).toFloat() * 100.0;
              audioTimeoutMs = payload.substring(i10+1, i11).toInt() * 1000;
              wallTimeoutMs = payload.substring(i11+1).toInt() * 1000;
              recalculateMath(); 
           }
        }
      }
    }
};

void setup() {
  Serial.begin(115200);
  recalculateMath(); 

  xTaskCreatePinnedToCore(audioTaskCode, "AudioTask", 10000, NULL, 1, NULL, 0);

  BLEDevice::init("HALO"); 
  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());
  BLEService *pService = pServer->createService(SERVICE_UUID);
  pTxCharacteristic = pService->createCharacteristic(CHARACTERISTIC_UUID_TX, BLECharacteristic::PROPERTY_NOTIFY);
  pTxCharacteristic->addDescriptor(new BLE2902());
  pRxCharacteristic = pService->createCharacteristic(CHARACTERISTIC_UUID_RX, BLECharacteristic::PROPERTY_WRITE);
  pRxCharacteristic->setCallbacks(new MyCallbacks());
  pService->start();
  pServer->getAdvertising()->start();

  lidarDown.begin(115200, SERIAL_8N1, LIDAR_DOWN_RX, LIDAR_DOWN_TX);
  lidarUp.begin(115200, SERIAL_8N1, LIDAR_UP_RX, LIDAR_UP_TX);
}

int readLiDAR(HardwareSerial &lidar) {
  int latest = -1;
  while (lidar.available() >= 9) {
    if (lidar.read() == 0x59) {
      if (lidar.peek() == 0x59) {
        lidar.read(); 
        int distL = lidar.read();
        int distH = lidar.read();
        for (int i = 0; i < 5; i++) lidar.read(); 
        latest = distL + (distH << 8);
      }
    }
  }
  return latest;
}

void loop() {
  if (!deviceConnected && oldDeviceConnected) { delay(500); pServer->startAdvertising(); oldDeviceConnected = deviceConnected; }
  if (deviceConnected && !oldDeviceConnected) { oldDeviceConnected = deviceConnected; }

  // HIGH SPEED SENSOR LOOP (50ms)
  if (millis() - lastSensorTime >= sensorIntervalMs) {
      lastSensorTime = millis();
      int tempDown = readLiDAR(lidarDown);
      int tempUp = readLiDAR(lidarUp);

      if (tempDown > 0 && tempDown <= 800) {
        if (emaDownDist < 0) { emaDownDist = tempDown; lastPrintDownDist = tempDown; safeGroundDist = tempDown; }
        else emaDownDist = (tempDown * SMOOTHING_FACTOR) + (emaDownDist * (1.0 - SMOOTHING_FACTOR));
      } else if (tempDown == 0 || tempDown > 800) { emaDownDist = tempDown; }

      if (tempUp > 0 && tempUp <= 800) {
        if (emaUpDist < 0) emaUpDist = tempUp; 
        else emaUpDist = (tempUp * SMOOTHING_FACTOR) + (emaUpDist * (1.0 - SMOOTHING_FACTOR));
      } else if (tempUp == 0 || tempUp > 800) { emaUpDist = tempUp; }

      if (abs(emaDownDist - EXPECTED_DOWN_DIST) < DOWN_VARIANCE || (TRACKING_MODE == 2 && abs(emaDownDist - lastPrintDownDist) < HAZARD_VERTICAL_CM)) {
          safeGroundDist = emaDownDist;
      }

      if (TRACKING_MODE == 1 && emaDownDist > 0 && emaDownDist < 800) {
          if (abs(emaDownDist - lastStableDist) < 8.0) { 
              if (millis() - stableStartTime > ADAPT_DELAY_MS) {
                  if (abs(emaDownDist - EXPECTED_DOWN_DIST) > 15.0) { 
                      float potentialHeight = emaDownDist * sin(FIXED_ANGLE_DOWN_DEG * (PI / 180.0));
                      if (potentialHeight >= MIN_HEIGHT_CM && potentialHeight <= MAX_HEIGHT_CM) {
                          MOUNT_HEIGHT_CM = potentialHeight;
                          recalculateMath();
                      }
                      stableStartTime = millis(); 
                  }
              }
          } else { lastStableDist = emaDownDist; stableStartTime = millis(); }
      }
  }

  // LOGIC LOOP
  if (millis() - lastPrintTime >= printIntervalMs) {
    lastPrintTime = millis();
    
    int upMsgId = 0; 
    int downMsgId = 0; 

    bool personOrWallAhead = (emaUpDist > 0 && emaUpDist <= FRONTAL_BLOCK_CM && emaDownDist > 0 && emaDownDist <= FRONTAL_BLOCK_CM);

    if (emaUpDist == -1) { upMsgId = 1; } 
    else if (personOrWallAhead) { upMsgId = 2; }
    else if (emaUpDist == 0 || emaUpDist > 800) { upMsgId = 0; }
    else if (emaUpDist <= CRITICAL_FACE_DIST) { upMsgId = 3; }
    else if (emaUpDist <= UPWARD_WARNING_CM) { upMsgId = 4; }
    
    if (emaDownDist == -1) { downMsgId = 1; }
    else if (personOrWallAhead) { downMsgId = 2; downDebounce = 0; lastPrintDownDist = emaDownDist; }
    else if (emaDownDist == 0 || emaDownDist > 800) { downMsgId = 5; downDebounce = 0; }
    else {
        if (TRACKING_MODE == 2) {
            float deltaDown = emaDownDist - lastPrintDownDist;
            if (deltaDown > HAZARD_VERTICAL_CM) {
                downDebounce++;
                if(downDebounce >= 3) { downMsgId = 6; } else { downMsgId = 8; }
            } else if (deltaDown < -HAZARD_VERTICAL_CM) {
                downDebounce++;
                if(downDebounce >= 3) { downMsgId = 7; } else { downMsgId = 8; } 
            } else { downMsgId = 0; downDebounce = 0; lastPrintDownDist = emaDownDist; }
        } else {
            if (emaDownDist > (EXPECTED_DOWN_DIST + DOWN_VARIANCE)) {
                downDebounce++;
                if(downDebounce >= 3) { downMsgId = 6; } else { downMsgId = 8; } 
            } else { downMsgId = 0; downDebounce = 0; }
        }
    }

    int reportedDownDist = (int)emaDownDist;
    if (MEMORY_BUFFER_ENABLED == 1 && (downMsgId == 6 || downMsgId == 8)) { 
        if (safeGroundDist > 0) { reportedDownDist = (int)safeGroundDist; }
    }

    // AUDIO PRIORITY
    String targetAlert = "";
    if (upMsgId == 2 || downMsgId == 2) { targetAlert = "Wall"; }
    else if (downMsgId == 6) { targetAlert = "Dropoff"; } 
    else if (downMsgId == 7) { targetAlert = "Obstacle"; }
    else if (upMsgId == 3) { targetAlert = "Head"; }
    else if (upMsgId == 4) { targetAlert = "Overhead"; } 

    if (targetAlert == "Wall") {
        if (!wallActive) {
            wallActive = true;
            wallStartTime = millis();
        }
    } else {
        wallActive = false;
    }

    if (targetAlert == "Overhead") {
        overheadAudioDebounce++;
        if (overheadAudioDebounce < 2) targetAlert = ""; 
    } else {
        overheadAudioDebounce = 0; 
    }

    if (targetAlert != "") {
        bool suppressWall = (targetAlert == "Wall" && wallTimeoutMs > 0 && (millis() - wallStartTime > wallTimeoutMs));

        if (!isMuted && !suppressWall && (targetAlert != lastPlayedAlert || (millis() - lastPlayedTime > audioTimeoutMs))) {
            if (targetAlert == "Wall") playAlert(wall, sizeof(wall));
            else if (targetAlert == "Dropoff") playAlert(dropoff, sizeof(dropoff));
            else if (targetAlert == "Obstacle") playAlert(obstacle, sizeof(obstacle));
            else if (targetAlert == "Head") playAlert(head, sizeof(head));
            else if (targetAlert == "Overhead") playAlert(overhead, sizeof(overhead));
            
            lastPlayedAlert = targetAlert;
            lastPlayedTime = millis();
        }
    } else {
        lastPlayedAlert = "";
    }

    // OPTIMIZED BLE SENDER
    bool stateChanged = (upMsgId != lastSentUpMsgId) || (downMsgId != lastSentDownMsgId);
    bool distChanged = (abs((int)emaUpDist - lastSentUpDist) >= 3) || (abs(reportedDownDist - lastSentDownDist) >= 3);
    bool heartbeat = (millis() - lastBleSendTime > 500); 

    if (deviceConnected && (stateChanged || distChanged || heartbeat)) {
        String blePayload = String((int)emaUpDist) + "," + String(upMsgId) + "|" +
                            String(reportedDownDist) + "," + String(downMsgId);
                            
        pTxCharacteristic->setValue(blePayload.c_str());
        pTxCharacteristic->notify();
        
        lastSentUpDist = (int)emaUpDist;
        lastSentDownDist = reportedDownDist;
        lastSentUpMsgId = upMsgId;
        lastSentDownMsgId = downMsgId;
        lastBleSendTime = millis();
    }
  }
}
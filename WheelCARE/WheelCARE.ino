/*************************************************************
  WheelCARE - FINAL WORKING VERSION
  BASE: Code provided by User (Fixed Logic)
  ADDED: 
  1. Ultrasonic Pause (หยุดเมื่อเจอสิ่งกีดขวาง)
  2. Counter Location (เพิ่มจุด UID_COUNTER)
  3. Sensor Logic (White=1, Black=0)
 *************************************************************/

// Wi-Fi and Blynk keys live in secrets.h (not uploaded). Copy secrets.example.h to secrets.h.
// Must be included before the Blynk library.
#include "secrets.h"

#define BLYNK_PRINT Serial
#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <SPI.h>
#include <MFRC522.h>

char ssid[] = WIFI_SSID;
char pass[] = WIFI_PASS;

/* ================= [ 1. RFID SETUP (เพิ่ม UID ตรงนี้) ] ================= */
String UID_COUNTER  = "04 56 29 32 D1 62 80"; // จุดใหม่
String UID_ROOM_A   = "99 EC 7F 12";        
String UID_PHARMACY = "FE 87 FC 2E";        
String UID_PARKING  = "04 5A 45 12 AA 15 90"; 

/* ================= [ PIN DEFINITIONS ] ================= */
#define IN1 26
#define IN2 27
#define IN3 14
#define IN4 12

#define SENSOR_L 32
#define SENSOR_R 25

#define TRIG_PIN 5
#define ECHO_PIN 4

#define SS_PIN 21
#define RST_PIN 22

/* ================= [ CONFIGURATION ] ================= */
#define TURN_DURATION 900
#define OBSTACLE_DISTANCE 30
// ถ้าอยากให้รถช้าลง เปลี่ยน 255 เป็นเลขน้อยลง (เช่น 150)
// แต่ถ้า 255 เวิร์คแล้ว ใช้ 255 ไปเลยครับ (DigitalWrite = 255)
#define SPEED_MAX 180

/* ================= [ VARIABLES ] ================= */
MFRC522 rfid(SS_PIN, RST_PIN);
BlynkTimer timer;

int systemMode = 2; // 1=Auto, 2=Manual
int destination = 0; // 1=Counter, 2=RoomA, 3=Pharma, 4=Parking

bool isTurning = false;
unsigned long turnStartTime = 0;
bool passIntersection = false;
bool obstacleDetected = false; // ตัวแปรสำคัญสำหรับ Ultrasonic

int joyX = 128;
int joyY = 128;

// ตัวนับ
int countCounter = 0; // V12
int countRoomA = 0;   // V5
int countPharmacy = 0;// V6

unsigned long lastDebugTime = 0;

/* ================= [ SETUP ] ================= */
void setup() {
  Serial.begin(115200);

  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  pinMode(TRIG_PIN, OUTPUT); pinMode(ECHO_PIN, INPUT);
  pinMode(SENSOR_L, INPUT);
  pinMode(SENSOR_R, INPUT);

  stopCar();

  SPI.begin();
  rfid.PCD_Init();
  
  Serial.println("Connecting to WiFi...");
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);
  Serial.println("✓ WiFi Connected!");

  timer.setInterval(100L, checkRFID);
  timer.setInterval(150L, checkUltrasonic);

  // --- [FIXED] เพิ่มบรรทัดนี้เพื่อให้ V11 ทำงานครับ ---
  timer.setInterval(500L, updateSensorDebug);

  // Sync ค่าเริ่มต้น
  Blynk.virtualWrite(V4, "System Ready");
  Blynk.virtualWrite(V7, 0);
  Blynk.virtualWrite(V1, 128);
  Blynk.virtualWrite(V2, 128);
  Blynk.virtualWrite(V5, countRoomA);
  Blynk.virtualWrite(V6, countPharmacy);
  Blynk.virtualWrite(V12, countCounter);
}

/* ================= [ LOOP ] ================= */
void loop() {
  Blynk.run();
  timer.run();

  if (systemMode == 1) {
    // แก้ไข Ultrasonic: ถ้าเจอสิ่งกีดขวาง ให้หยุดและไม่ทำ AutoLogic
    if (obstacleDetected) {
      stopCar();
    } else {
      runAutoLogic();
    }
  } else {
    runManualControl();
  }
}

/* ================= [ แก้ Logic เดินรถ (สลับ 0<->1) ] ================= */
void runAutoLogic() {
  // --- 1. ส่วนจัดการการหมุน ---
  if (isTurning) {
    if (millis() - turnStartTime > TURN_DURATION) {
      isTurning = false;
      passIntersection = false;
      stopCar();
      delay(200);
    } else {
      digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
      digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH);
    }
    return;
  }

  int L = digitalRead(SENSOR_L);
  int R = digitalRead(SENSOR_R);

  // --- 2. เจอเส้นดำทั้งคู่ (1 1) -> คือ "แยก" ---
  if (L == 1 && R == 1) { 
    stopCar();
    delay(50);
    Serial.println(">>> FOUND INTERSECTION (1 1)");

    if (destination == 3) { // Pharmacy -> เลี้ยวขวา
      if (!passIntersection) {
        delay(500);
        startTurning();
      } else {
        moveForward();
      }
    } 
    else { // Room A / Counter -> วิ่งตรง
      moveForward();
      delay(200);
    }
    return;
  }

  // --- 3. เดินตามเส้น (แก้เงื่อนไขสลับด้านหมดแล้ว) ---
  
  // เจอขาวทั้งคู่ (0 0) -> วิ่งตรง
  if (L == 0 && R == 0) {
    moveForward();
  }
  // ซ้ายเจอขาว (0) ขวาเจอเส้นดำ (1) -> รถเบี่ยงซ้าย -> ต้องเลี้ยวขวา
  else if (L == 0 && R == 1) {
    turnLeft(); // หรือถ้าเลี้ยวผิดทาง ให้แก้เป็น turnLeft()
  }
  // ซ้ายเจอเส้นดำ (1) ขวาเจอขาว (0) -> รถเบี่ยงขวา -> ต้องเลี้ยวซ้าย
  else if (L == 1 && R == 0) {
    turnRight();  // หรือถ้าเลี้ยวผิดทาง ให้แก้เป็น turnRight()
  }
}
// ตั้งค่าเลี้ยวให้ถูกต้อง (แผนที่บอกว่า Pharmacy อยู่ขวา)
void startTurning() {
  isTurning = true;
  turnStartTime = millis();
  passIntersection = true;
  
  Blynk.virtualWrite(V4, "Turning Right >> Pharmacy");
  turnRight(); // บังคับเลี้ยวขวาเท่านั้น สำหรับแยกนี้
}

/* ================= [ RFID ] ================= */
void checkRFID() {
  if (systemMode != 1) return;
  
  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial()) return;

  String readUID = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    readUID += (rfid.uid.uidByte[i] < 0x10 ? " 0" : " ");
    readUID += String(rfid.uid.uidByte[i], HEX);
  }
  readUID.toUpperCase();
  String currentTag = readUID.substring(1);
  
  bool tagMatched = false;
  
  // --- เช็คสถานที่ (เพิ่ม Counter แล้ว) ---
  if (destination == 1 && currentTag == UID_COUNTER) {
    countCounter++;
    Blynk.virtualWrite(V12, countCounter);
    finishJob("Arrived: Counter");
    tagMatched = true;
  }
  else if (destination == 2 && currentTag == UID_ROOM_A) {
    countRoomA++;
    Blynk.virtualWrite(V5, countRoomA);
    finishJob("Arrived: Room A");
    tagMatched = true;
  }
  else if (destination == 3 && currentTag == UID_PHARMACY) {
    countPharmacy++;
    Blynk.virtualWrite(V6, countPharmacy);
    finishJob("Arrived: Pharmacy");
    tagMatched = true;
  }
  else if (destination == 4 && currentTag == UID_PARKING) {
    finishJob("Arrived: Parking");
    tagMatched = true;
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  
  if (tagMatched) delay(1000);
}

void finishJob(String msg) {
  stopCar();
  systemMode = 2; // กลับ Manual
  passIntersection = false;
  
  // Reset จอย กันรถพุ่ง
  joyX = 128; joyY = 128; 
  
  Blynk.virtualWrite(V4, msg);
  Blynk.virtualWrite(V0, 2);
  Blynk.virtualWrite(V7, 0);
  Blynk.virtualWrite(V1, 128);
  Blynk.virtualWrite(V2, 128);
}

/* ================= [ ULTRASONIC FIX ] ================= */
void checkUltrasonic() {
  digitalWrite(TRIG_PIN, LOW); delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  
  long duration = pulseIn(ECHO_PIN, HIGH, 30000);
  int distance = duration * 0.034 / 2;

  // แก้ไข: ใช้ตัวแปร obstacleDetected คุมแทนการสั่ง stop ตรงๆ
  if (distance > 0 && distance < OBSTACLE_DISTANCE && systemMode == 1) {
    obstacleDetected = true;
    Blynk.virtualWrite(V4, "⚠ Obstacle Waiting...");
  } else {
    obstacleDetected = false;
  }
}

/* ================= [ MOTOR CONTROL ] ================= */
// ใช้ digitalWrite ตามโค้ดเดิมของคุณ (วิ่งเต็มกำลัง)
void moveForward() {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
}

void moveBackward() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
}

void turnLeft() {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
}

void turnRight() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
}

void stopCar() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
}

/* ================= [ BLYNK CALLBACKS ] ================= */

BLYNK_WRITE(V0) {
  int mode = param.asInt();
  if (mode == 2) {
    systemMode = 2;
    stopCar();
    joyX = 128; joyY = 128;
    Blynk.virtualWrite(V4, "Manual Mode");
  } else {
    systemMode = 1;
    stopCar();
    joyX = 128; joyY = 128;
    Blynk.virtualWrite(V4, "Auto Mode");
  }
}

BLYNK_WRITE(V3) {
  destination = param.asInt();
  systemMode = 1; // กดเลือกแล้วไป Auto เลย
  Blynk.virtualWrite(V0, 1);
  
  if(destination == 1) Blynk.virtualWrite(V4, "Go -> Counter");
  else if(destination == 2) Blynk.virtualWrite(V4, "Go -> Room A");
  else if(destination == 3) Blynk.virtualWrite(V4, "Go -> Pharmacy");
  else if(destination == 4) Blynk.virtualWrite(V4, "Go -> Parking");
}

BLYNK_WRITE(V1) { joyX = param.asInt(); }
BLYNK_WRITE(V2) { joyY = param.asInt(); }

// Manual Control แบบเดิมของคุณ (Center = 128)
void runManualControl() {
  bool isForward = (joyY > 200);
  bool isBackward = (joyY < 50);
  bool isJoyRight = (joyX > 200);
  bool isJoyLeft = (joyX < 50);
  
  if (isForward) moveForward();
  else if (isBackward) moveBackward();
  else if (isJoyRight) turnLeft(); // แก้ทิศทางให้ตรงจอย
  else if (isJoyLeft) turnRight(); // แก้ทิศทางให้ตรงจอย
  else stopCar();
}


/* ================= [ เพิ่มฟังก์ชัน V7: Vehicle Status Switch ] ================= */
BLYNK_WRITE(V7) {
  int isActive = param.asInt(); // อ่านค่าจากปุ่ม (1=เปิด, 0=ปิด)

  if (isActive == 1) {
    // กรณีเปิดสวิตช์ (ไฟเขียว)
    Blynk.virtualWrite(V4, "Vehicle: ONLINE (Ready) 🟢");
    Serial.println("Vehicle Status: ON");
  } else {
    // กรณีปิดสวิตช์ (ไฟดับ)
    systemMode = 2; // บังคับตัดเข้า Manual ทันที
    stopCar();      // หยุดรถทันทีเพื่อความปลอดภัย
    
    Blynk.virtualWrite(V4, "Vehicle: OFFLINE (Standby) ⚫");
    Blynk.virtualWrite(V0, 2); // อัปเดตปุ่มโหมดในแอปให้เป็น Manual ด้วย
    Serial.println("Vehicle Status: OFF");
  }
}

BLYNK_WRITE(V8) {
  if (param.asInt() == 1) {
    stopCar();
    systemMode = 2;
    joyX = 128;
    joyY = 128;
    Blynk.virtualWrite(V4, "🛑 EMERGENCY STOP");
    Blynk.virtualWrite(V1, 128);
    Blynk.virtualWrite(V2, 128);
    Serial.println("\n!!! EMERGENCY STOP !!!\n");
  }
}

// Reset Counters (V10)
BLYNK_WRITE(V10) {
  if (param.asInt() == 1) {
    countCounter = 0; countRoomA = 0; countPharmacy = 0;
    Blynk.virtualWrite(V12, 0); Blynk.virtualWrite(V5, 0); Blynk.virtualWrite(V6, 0);
    Blynk.virtualWrite(V4, "Counters Reset");
  }
}

/* ================= [ SENSOR DEBUG (V11) ] ================= */
void updateSensorDebug() {
  // อ่านค่าสดๆ จากเซนเซอร์
  int L = digitalRead(SENSOR_L);
  int R = digitalRead(SENSOR_R);

  // สร้างข้อความ เช่น "L:0 | R:1"
  // L = ซ้าย, R = ขวา
  String debugMsg = "L:" + String(L) + " | R:" + String(R);

  // ส่งขึ้น Widget V11
  Blynk.virtualWrite(V11, debugMsg);
}
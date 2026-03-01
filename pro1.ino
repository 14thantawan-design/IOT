#include "DHT.h"
#include <WiFi.h>
#include <WiFiManager.h> 

#include <Firebase_ESP_Client.h>
#include "addons/TokenHelper.h"
#include "addons/RTDBHelper.h"

// ==========================================
// การตั้งค่า Telegram Bot (เพิ่มใหม่ตรงนี้)
// ==========================================
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

#define BOT_TOKEN "8305013135:AAFA-lCFD6YrJ7fozzkdBembMTdLgZ_bv0Q"
#define CHAT_ID "8306475250"

WiFiClientSecure secured_client;
UniversalTelegramBot bot(BOT_TOKEN, secured_client);

// ==========================================
// 1. การตั้งค่าพินและอุปกรณ์
// ==========================================
const int LED_WIFI_PIN = 32;   
const int LED_ERROR_PIN = 33; 
const int DHT_PIN = 4;        
const int FAN_PIN = 18;       
const int LED_TEMP_PIN = 14;  
const int LDR_PIN = 35;       
const int LED_LDR_PIN = 25;   
const int SOIL_MOISTURE_PIN = 34; 
const int RELAY_PUMP_PIN = 19;    
const int LED_PUMP_PIN = 12;
const int LED_LDR_STATUS_PIN = 27; // 🌟 เพิ่มบรรทัดนี้: ขา LED ตัวใหม่สำหรับแสดงสถานะ
      

#define DHT_TYPE DHT22
DHT dht(DHT_PIN, DHT_TYPE);

float TEMP_THRESHOLD = 26.0;   
int LIGHT_THRESHOLD = 1500;    
int DRY_THRESHOLD = 2500;      

bool isAutoMode = true; 
bool manualPumpState = LOW;
bool manualLightState = LOW;
bool manualFanState = LOW;

// ==========================================
// 2. ตั้งค่า Firebase
// ==========================================
//#define API_KEY "AIzaSyDYLhhNmcIPVgNeX_LzwfKpTrbEadX02Ak"
#define API_KEY "AIzaSyBLscamDLlCYiby8pBzLRU5spRBuQpinRE"
#define DATABASE_URL "https://iot-rmuti-default-rtdb.asia-southeast1.firebasedatabase.app"
//#define DATABASE_URL "https://smart-iot-4d506-default-rtdb.asia-southeast1.firebasedatabase.app/"

FirebaseData fbdo;       
FirebaseData streamDo;   
FirebaseAuth auth;
FirebaseConfig config;
bool signupOK = false;
bool firebaseInitialized = false; 

WiFiManager wm;

// ตัวแปรจับเวลา
unsigned long previousSensorTime = 0;
const long sensorInterval = 2000; 
unsigned long previousRealtimeTime = 0;
const long realtimeInterval = 5000; 
unsigned long previousHistoryTime = 0;
const long historyInterval = 15000; 
unsigned long previousWifiBlink = 0;
unsigned long previousErrorBlink = 0;

// 🌟 สร้างตัวแปรส่วนกลางเพื่อเก็บค่าเซนเซอร์และสถานะ Error
float currentTemp = 0.0;
float currentHumi = 0.0;
int currentLdr = 0;
int currentSoil = 0;
bool dhtError = false;
bool ldrError = false;
bool soilError = false;
bool sensorError = false;
bool modeChanged = false;

// ==========================================
// ตัวแปรความจำสำหรับการแจ้งเตือน (ป้องกันการส่งข้อความซ้ำรัวๆ)
// ==========================================
bool notifiedDhtError = false;
bool notifiedLdrError = false;
bool notifiedSoilError = false;
bool lastPumpState = LOW;
bool lastFanState = LOW;
bool lastLightState = LOW;


// ==========================================
// ฟังก์ชัน Callback (อัปเดตใหม่: รองรับการอ่าน JSON)
// ==========================================
void streamCallback(FirebaseStream data) {
  String path = data.dataPath();
  String dataType = data.dataType(); // เช็คประเภทข้อมูลที่เข้ามา

  // กรณีที่ 1: รับข้อมูลมาเป็นก้อน JSON
  if (dataType == "json") {
    FirebaseJson &json = data.jsonObject();
    FirebaseJsonData result;

    // 1.1 เช็คว่ามีคำสั่งเปลี่ยนโหมดมาด้วยไหม
    if (json.get(result, "mode")) {
      isAutoMode = (result.stringValue == "1");
      modeChanged = true;
    }

    // 1.2 เช็คคำสั่งปั๊มน้ำ
    if (json.get(result, "pump")) {
      manualPumpState = (result.stringValue == "1") ? HIGH : LOW;
      if (!isAutoMode) { 
        if (manualPumpState == HIGH) turnRelayOn(); else turnRelayOff();
      }
    }
    
    // 1.3 เช็คคำสั่งหลอดไฟ
    if (json.get(result, "light")) {
      manualLightState = (result.stringValue == "1") ? HIGH : LOW;
      if (!isAutoMode) {
        digitalWrite(LED_LDR_PIN, manualLightState);
        digitalWrite(LED_LDR_STATUS_PIN, manualLightState);
      }
    }

    // 1.4 เช็คคำสั่งพัดลม
    if (json.get(result, "fan")) {
      manualFanState = (result.stringValue == "1") ? HIGH : LOW;
      if (!isAutoMode) {
        digitalWrite(FAN_PIN, manualFanState); 
        digitalWrite(LED_TEMP_PIN, manualFanState);
      }
    }

    // ==========================================
    // [เพิ่มใหม่] 1.5 เช็คคำสั่งรีเซ็ต WiFi
    // ==========================================
    if (json.get(result, "reset_wifi")) {
      if (result.stringValue == "1") {
        Serial.println("\n[SYSTEM] รับคำสั่งล้างค่า WiFi! กำลังรีสตาร์ทบอร์ด...");
        sendTelegramMessage("⚠️ ระบบถูกสั่งล้างค่าเครือข่าย WiFi กรุณาตั้งค่าใหม่ผ่านมือถือ");
        wm.resetSettings(); // ลบข้อมูล WiFi ที่จำไว้ทิ้ง
        ESP.restart();      // สั่งรีสตาร์ทบอร์ด
      }
    }
  }
  
  // กรณีที่ 2: รับข้อมูลมาเป็น String เดี่ยวๆ 
  else if (dataType == "string" || dataType == "int") {
    String value = data.stringData();
    
    if (path == "/mode") {
      isAutoMode = (value == "1");
      modeChanged = true;
    }
    else if (path == "/pump") { 
      manualPumpState = (value == "1") ? HIGH : LOW; 
      isAutoMode = false; modeChanged = true; 
      if (manualPumpState == HIGH) turnRelayOn(); else turnRelayOff();
    }
    else if (path == "/light") { 
      manualLightState = (value == "1") ? HIGH : LOW; 
      isAutoMode = false; modeChanged = true; 
      digitalWrite(LED_LDR_PIN, manualLightState);
      digitalWrite(LED_LDR_STATUS_PIN, manualLightState);
    }
    else if (path == "/fan") { 
      manualFanState = (value == "1") ? HIGH : LOW; 
      isAutoMode = false; modeChanged = true; 
      digitalWrite(FAN_PIN, manualFanState); 
      digitalWrite(LED_TEMP_PIN, manualFanState);
    }
    // ==========================================
    // [เพิ่มใหม่] เช็คคำสั่งรีเซ็ต WiFi (แบบ Path เดี่ยว)
    // ==========================================
    else if (path == "/reset_wifi" && value == "1") {
      Serial.println("\n[SYSTEM] รับคำสั่งล้างค่า WiFi! กำลังรีสตาร์ทบอร์ด...");
      sendTelegramMessage("⚠️ ระบบถูกสั่งล้างค่าเครือข่าย WiFi กรุณาตั้งค่าใหม่ผ่านมือถือ");
      wm.resetSettings(); // ลบข้อมูล WiFi ที่จำไว้ทิ้ง
      ESP.restart();      // สั่งรีสตาร์ทบอร์ด
    }
  }
}
void streamTimeoutCallback(bool timeout) {}

// ==========================================
// Setup
// ==========================================
void setup() {
  Serial.begin(115200);

  // เพิ่มบรรทัดนี้เพื่อเชื่อมต่อ Telegram อย่างปลอดภัย
  secured_client.setInsecure();

  dht.begin();
  
  pinMode(FAN_PIN, OUTPUT); pinMode(LED_TEMP_PIN, OUTPUT);
  pinMode(LED_LDR_PIN, OUTPUT); pinMode(LED_PUMP_PIN, OUTPUT);
  pinMode(LED_WIFI_PIN, OUTPUT); pinMode(LED_ERROR_PIN, OUTPUT); 
  pinMode(SOIL_MOISTURE_PIN, INPUT);
  pinMode(LED_LDR_STATUS_PIN, OUTPUT);
  
  digitalWrite(FAN_PIN, LOW); digitalWrite(LED_TEMP_PIN, LOW);
  digitalWrite(LED_LDR_PIN, LOW); digitalWrite(LED_ERROR_PIN, LOW);
  digitalWrite(LED_LDR_STATUS_PIN, LOW);
  turnRelayOff(); 

  Serial.println("\n\n========================================");
  Serial.println("   🌱 SMART GREENHOUSE STARTING... 🌱   ");
  Serial.println("========================================");

  wm.setConfigPortalBlocking(false);
  wm.autoConnect("SmartFarm_AP");
}

// ==========================================
// Loop 
// ==========================================
void loop() {
  unsigned long currentMillis = millis(); 
  wm.process();

  // ----------------------------------------------------
  // จัดการเน็ตเวิร์ค & Firebase
  // ----------------------------------------------------
  if (WiFi.status() == WL_CONNECTED) {
    digitalWrite(LED_WIFI_PIN, HIGH);
    if (!firebaseInitialized) {
      Serial.println("\n[WIFI] Connected! Initializing Firebase Cloud...");
      config.api_key = API_KEY;
      config.database_url = DATABASE_URL;
      config.timeout.serverResponse = 10 * 1000; 

      // 1. ตรวจสอบการยืนยันตัวตน (SignUp)
      Serial.print("[FIREBASE] กำลังทำ Authentication (SignUp)... ");
      if (Firebase.signUp(&config, &auth, "", "")) { 
        Serial.println("สำเร็จ (SUCCESS)");
        signupOK = true; 
      } else {
        Serial.printf("ล้มเหลว (FAILED)! Error: %s\n", config.signer.signupError.message.c_str());
      }

      fbdo.setBSSLBufferSize(4096, 1024);
      streamDo.setBSSLBufferSize(4096, 1024);
      
      // 2. ตรวจสอบการเริ่มต้น Firebase
      Serial.print("[FIREBASE] กำลังเริ่มเชื่อมต่อ (Begin)... ");
      Firebase.begin(&config, &auth);
      Serial.println("สำเร็จ");

      // 3. ตรวจสอบการเชื่อมต่อ Stream สำหรับรับคำสั่ง
      Serial.print("[FIREBASE] กำลังเริ่ม Stream เพื่อรอรับคำสั่ง... ");
      Firebase.RTDB.beginStream(&streamDo, "/greenhouse/control");
      Firebase.RTDB.setStreamCallback(&streamDo, streamCallback, streamTimeoutCallback);
      Serial.println("สำเร็จ");
      
      firebaseInitialized = true;

      // 4. ตรวจสอบการส่งข้อความ Telegram
      Serial.print("[TELEGRAM] กำลังส่งข้อความทดสอบ... ");
      sendTelegramMessage("✅ ระบบ Smart Greenhouse เชื่อมต่อ WiFi สำเร็จและพร้อมทำงานแล้วครับ!");
      Serial.println("[TELEGRAM] ส่งข้อความทดสอบเสร็จสิ้น!");
    }
  } else {
    if (currentMillis - previousWifiBlink >= 500) { previousWifiBlink = currentMillis; digitalWrite(LED_WIFI_PIN, !digitalRead(LED_WIFI_PIN)); }
    firebaseInitialized = false; 
  }

  // 🚨 จัดการไฟ LED Error บนบอร์ด
  if (sensorError) {
    if (currentMillis - previousErrorBlink >= 250) { previousErrorBlink = currentMillis; digitalWrite(LED_ERROR_PIN, !digitalRead(LED_ERROR_PIN)); }
  } else { digitalWrite(LED_ERROR_PIN, LOW); }

  // ----------------------------------------------------
  // 1. Edge Computing Logic (ทำงานทุก 2 วินาที)
  // ----------------------------------------------------
  if (currentMillis - previousSensorTime >= sensorInterval) {
    previousSensorTime = currentMillis; 
    
    // อ่านค่าเซนเซอร์เก็บไว้ในตัวแปรส่วนกลาง
    currentTemp = dht.readTemperature(); 
    currentHumi = dht.readHumidity(); 
    currentLdr = analogRead(LDR_PIN); 
    currentSoil = analogRead(SOIL_MOISTURE_PIN);

    // 🌟 อัปเดตการตรวจสอบสถานะสายหลุด 🌟
    // ถ้าค่าน้อยกว่า 10 (ช็อตลงกราวด์) หรือ มากกว่า 4000 (ขาลอย/สัญญาณรบกวน) ถือว่า Error
    dhtError = isnan(currentTemp) || isnan(currentHumi);
    ldrError = (currentLdr < 10 || currentLdr > 4000);   
    soilError = (currentSoil < 10 || currentSoil > 4000); 
    sensorError = (dhtError || ldrError || soilError);

    Serial.println("\n--- 📊 SENSOR STATUS ---");
    if (dhtError) { Serial.println("🌡️ Temp/Humi : [ERROR]"); } else { Serial.printf("🌡️ Temp: %.1f °C | 💧 Humi: %.1f %%\n", currentTemp, currentHumi); }
    if (ldrError) { Serial.println("☀️ Light     : [ERROR]"); } else { Serial.printf("☀️ Light Raw : %d\n", currentLdr); }
    if (soilError) { Serial.println("🪴 Soil      : [ERROR]"); } else { Serial.printf("🪴 Soil Raw  : %d\n", currentSoil); }
    Serial.printf("⚙️ Mode: %s\n", isAutoMode ? "AUTO" : "MANUAL (OVERRIDE)");

    // 🔥 ระบบทำงานอัตโนมัติ 
    if (isAutoMode) {
      if (!soilError && currentSoil > DRY_THRESHOLD) { turnRelayOn(); } else { turnRelayOff(); }
      if (!ldrError && currentLdr > LIGHT_THRESHOLD) { digitalWrite(LED_LDR_PIN, HIGH); digitalWrite(LED_LDR_STATUS_PIN, HIGH); } else { digitalWrite(LED_LDR_PIN, LOW); digitalWrite(LED_LDR_STATUS_PIN, LOW); }
      if (!dhtError && currentTemp > TEMP_THRESHOLD) { digitalWrite(FAN_PIN, HIGH); digitalWrite(LED_TEMP_PIN, HIGH); } else { digitalWrite(FAN_PIN, LOW); digitalWrite(LED_TEMP_PIN, LOW); }
    } else {
      if (manualPumpState == HIGH) { turnRelayOn(); } else { turnRelayOff(); }
      digitalWrite(LED_LDR_PIN, manualLightState); 
      digitalWrite(LED_LDR_STATUS_PIN, manualLightState);
      digitalWrite(FAN_PIN, manualFanState); digitalWrite(LED_TEMP_PIN, manualFanState); 
    }

    // ==========================================
    // 🔔 ระบบแจ้งเตือนผ่าน Telegram
    // ==========================================
    
    // 1. แจ้งเตือนเซนเซอร์ DHT (อุณหภูมิ/ความชื้น)
    if (dhtError && !notifiedDhtError) {
      sendTelegramMessage("⚠️ แจ้งเตือน: เซนเซอร์อุณหภูมิ/ความชื้น (DHT) สายหลุดหรือมีปัญหา!");
      notifiedDhtError = true; // จำไว้ว่าส่งเตือนไปแล้ว
    } else if (!dhtError && notifiedDhtError) {
      sendTelegramMessage("✅ เซนเซอร์อุณหภูมิ/ความชื้น (DHT) กลับมาทำงานปกติแล้ว");
      notifiedDhtError = false; // รีเซ็ตความจำ
    }

    // 2. แจ้งเตือนเซนเซอร์ความชื้นดิน (Soil)
    if (soilError && !notifiedSoilError) {
      sendTelegramMessage("⚠️ แจ้งเตือน: เซนเซอร์ความชื้นดิน มีปัญหา!");
      notifiedSoilError = true;
    } else if (!soilError && notifiedSoilError) {
      sendTelegramMessage("✅ เซนเซอร์ความชื้นดิน กลับมาทำงานปกติแล้ว");
      notifiedSoilError = false;
    }

    // 3. แจ้งเตือนสถานะ ปั๊มน้ำ (เช็คจากไฟ LED_PUMP_PIN ที่เราทำคู่กันไว้)
    bool currentPumpState = digitalRead(LED_PUMP_PIN);
    if (currentPumpState != lastPumpState) { // ถ้าสถานะเปลี่ยนไปจากเดิม
      if (currentPumpState == HIGH) {
        sendTelegramMessage("💧 ปั๊มน้ำ: เริ่มรดน้ำแล้ว");
      } else {
        sendTelegramMessage("🛑 ปั๊มน้ำ: หยุดรดน้ำ");
      }
      lastPumpState = currentPumpState; // อัปเดตความจำ
    }

    // 4. แจ้งเตือนสถานะ พัดลมระบายอากาศ
    bool currentFanState = digitalRead(FAN_PIN);
    if (currentFanState != lastFanState) {
      if (currentFanState == HIGH) {
        sendTelegramMessage("💨 พัดลมระบายอากาศ: เริ่มทำงาน");
      } else {
        sendTelegramMessage("🛑 พัดลมระบายอากาศ: หยุดทำงาน");
      }
      lastFanState = currentFanState;
    }

    // ==========================================
    // แจ้งเตือนสำหรับ LDR ที่เพิ่มใหม่
    // ==========================================
    
    // แจ้งเตือนเซนเซอร์แสง (LDR) มีปัญหา
    if (ldrError && !notifiedLdrError) {
      sendTelegramMessage("⚠️ แจ้งเตือน: เซนเซอร์แสง (LDR) มีปัญหาหรืออ่านค่าผิดปกติ!");
      notifiedLdrError = true; // จำไว้ว่าส่งเตือนไปแล้ว
    } else if (!ldrError && notifiedLdrError) {
      sendTelegramMessage("✅ เซนเซอร์แสง (LDR) กลับมาทำงานปกติแล้ว");
      notifiedLdrError = false; // รีเซ็ตความจำ
    }

    // แจ้งเตือนสถานะ ไฟส่องสว่าง (เช็คจากขา LED_LDR_PIN)
    bool currentLightState = digitalRead(LED_LDR_PIN);
    if (currentLightState != lastLightState) { // ถ้าสถานะเปลี่ยนไปจากเดิม
      if (currentLightState == HIGH) {
        sendTelegramMessage("💡 ไฟส่องสว่าง: เปิดทำงานแล้ว");
      } else {
        sendTelegramMessage("🌑 ไฟส่องสว่าง: ปิดการทำงาน");
      }
      lastLightState = currentLightState; // อัปเดตความจำ
    }
  }

  // ----------------------------------------------------
  // 2. Cloud Sync
  // ----------------------------------------------------
  if (firebaseInitialized && Firebase.ready() && signupOK) {
    
    if (modeChanged) {
      Firebase.RTDB.setString(&fbdo, "/greenhouse/realtime/mode", isAutoMode ? "Auto" : "Override");
      modeChanged = false; 
    }
    // อัปเดตข้อมูลสด (ส่งรหัส -999 ถ้าเซนเซอร์พังเพื่อให้หน้าเว็บรู้)
    else if (currentMillis - previousRealtimeTime >= realtimeInterval) {
      previousRealtimeTime = currentMillis;
      
      FirebaseJson rtJson;
      rtJson.set("temp", dhtError ? -999 : currentTemp); 
      rtJson.set("humi", dhtError ? -999 : currentHumi);
      rtJson.set("light", ldrError ? -999 : currentLdr); 
      rtJson.set("soil", soilError ? -999 : currentSoil);
      rtJson.set("mode", isAutoMode ? "Auto" : "Override");
      Firebase.RTDB.setJSON(&fbdo, "/greenhouse/realtime", &rtJson);
    }
    // บันทึกประวัติ (บันทึกเฉพาะตอนที่ไม่มี Error จะได้ไม่กวนกราฟข้อมูล)
    else if (currentMillis - previousHistoryTime >= historyInterval) {
      previousHistoryTime = currentMillis;
      if (!sensorError) {
        FirebaseJson historyJson;
        historyJson.set("temp", currentTemp); historyJson.set("humi", currentHumi);
        historyJson.set("light", currentLdr); historyJson.set("soil", currentSoil);
        historyJson.set("mode", isAutoMode ? "Auto" : "Manual");
        Firebase.RTDB.pushJSON(&fbdo, "/greenhouse/history_log", &historyJson);
      }
    }
  }
}

void turnRelayOn() { pinMode(RELAY_PUMP_PIN, OUTPUT); digitalWrite(RELAY_PUMP_PIN, LOW); digitalWrite(LED_PUMP_PIN, HIGH); }
void turnRelayOff() { pinMode(RELAY_PUMP_PIN, INPUT); digitalWrite(LED_PUMP_PIN, LOW); }

// ==========================================
// ฟังก์ชันสำหรับส่งข้อความเข้า Telegram
// ==========================================
void sendTelegramMessage(String message) {
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("📨 กำลังส่งข้อความ Telegram: " + message);
    bot.sendMessage(CHAT_ID, message, "");
  } else {
    Serial.println("❌ ส่งข้อความไม่ได้: ไม่มีสัญญาณ WiFi");
  }
}
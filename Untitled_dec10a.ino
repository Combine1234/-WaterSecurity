#include "arduino_secrets.h"
#include "thingProperties.h"
#include "DHT.h"
#include <Servo.h>

// ----------------------------- Constants & Pin Definitions -----------------------------
const int PING_PIN = 13;         // Ultrasonic sensor trigger pin
const int IN_PIN = 12;           // Ultrasonic sensor echo pin
const int IR_SENSOR_PIN = 3;     // IR sensor pin
const int IR_SENSOR = 9;
//const int TOUCH_SENSOR = 9;
const int DHT_PIN = 2;           // DHT sensor pin
const int RESCUE_SENSOR_PIN = 4; // Rescue mission sensor pin
const int BUZZER_PIN = 5;           // Buzzer pin
const int WATER_S_LV1 = 7;
const int WATER_L_LV1 = 8;  
const int WATER_L_LV2 = 10; 

const int PULSES_PER_REV = 20;   // Pulses per revolution for RPM calculation
const long MEASUREMENT_INTERVAL = 1000; // Measurement interval in ms

String RAIN_CLASS;
String WATER_CLASS;
String WIND;
float WATER_TIME;
int RAIN_LV ;
unsigned long startTime = 0;   // เวลาที่เริ่มจับเวลา WATER_L_LV1_V
unsigned long intervalStart = 0; // เวลาที่เริ่มจับช่วง 10 วินาที
bool isTiming = false;        // สถานะจับเวลา
unsigned long time1 = 0;

const float area_cm2 = 1.0;


#define DHTTYPE DHT11 // DHT11 sensor type

// ----------------------------- Variables -----------------------------
DHT dht(DHT_PIN, DHTTYPE);
volatile int pulseCount = 0;     // Counter for sensor pulses
unsigned long previousMillis = 0; // Timing variable for measurements

float height = 100 , diff_distance = 0;
int IR_SENSOR_V;

// ----------------------------- Setup -----------------------------
void setup() {
  // Initialize Serial Monitor
  Serial.begin(9600);
  delay(1500);

  // Initialize IoT Cloud properties
  initProperties();
  ArduinoCloud.begin(ArduinoIoTPreferredConnection);
  setDebugMessageLevel(2);
  ArduinoCloud.printDebugInfo();

  // Initialize DHT sensor
  dht.begin();
  Serial.println("Status\tHumidity (%)\tTemperature (C)\t(F)");

  // Setup pin modes and interrupts
  pinMode(WATER_S_LV1, INPUT_PULLUP);
  pinMode(WATER_L_LV1, INPUT_PULLUP);
  pinMode(WATER_L_LV2, INPUT_PULLUP);


  pinMode(RESCUE_SENSOR_PIN, INPUT);
  pinMode(IR_SENSOR_PIN, INPUT_PULLUP);
  pinMode(IR_SENSOR, INPUT);

  pinMode(BUZZER_PIN,OUTPUT);
  attachInterrupt(digitalPinToInterrupt(IR_SENSOR_PIN), countPulses, FALLING);

  digitalWrite(BUZZER_PIN, 255);
  buzzer = true;

  delay(100);
}

// ----------------------------- Main Loop -----------------------------
void loop() {
  ArduinoCloud.update(); // Update IoT Cloud variables

  // Update water level from ultrasonic sensor
  waterLV = getWaterLevel();

  // Update temperature and humidity from DHT sensor
  updateTemperatureAndHumidity();

  // Calculate and update RPM
  updateRPM();
  waterClass = WATER_CLASS +" // " + RAIN_CLASS +" "+ RAIN_LV + " cm/s" + " Flood in " + WATER_TIME + " sec" + " // " + WIND + " m/s";

  //volume();

  Serial.println(waterClass);
  Serial.println(WIND);
  Serial.print(waterLV);
  Serial.println(" cm");
  Serial.println(humi);

  delay(500); // Small delay for stability
}

// ----------------------------- Functions -----------------------------

/**
 * Reads distance using the ultrasonic sensor, updates the water level class, 
 * and controls the buzzer accordingly.
 * @return Distance in cm
 */
float getWaterLevel() {
  long duration, distance;
  
  // Trigger ultrasonic sensor
  pinMode(PING_PIN, OUTPUT);
  digitalWrite(PING_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(PING_PIN, HIGH);
  delayMicroseconds(5);
  digitalWrite(PING_PIN, LOW);

  pinMode(IN_PIN, INPUT);
  duration = pulseIn(IN_PIN, HIGH);
  distance = microsecondsToCentimeters(duration);
  diff_distance = 7 - distance;

  // Update water level class and buzzer
  updateWaterClass(diff_distance);
  
  return diff_distance;
}
/**
 * Updates water level class and controls the buzzer based on the difference.
 * @param diff Distance difference from the height threshold
 */
void updateWaterClass(float diff) {
  if (diff <= 1 && diff >= 0) {
    WATER_CLASS = "Low Water";
    analogWrite(BUZZER_PIN, 255);
    /*
    digitalWrite(BUZZER_PIN, HIGH);
    delay(300);
    digitalWrite(BUZZER_PIN, LOW);+
    delay(300);
    digitalWrite(BUZZER_PIN, HIGH);
    delay(300);
    */
  } else if (diff > 1 && diff <= 2) {
    WATER_CLASS = "Medium Water";
    analogWrite(BUZZER_PIN, 255);
    /*
    digitalWrite(BUZZER_PIN, HIGH);
    delay(150);
    digitalWrite(BUZZER_PIN, LOW);
    delay(150);
    digitalWrite(BUZZER_PIN, HIGH);
    delay(150);
    */
  } else if (diff > 2 && diff <= 16) {
    WATER_CLASS = "High Water";
    //analogWrite(BUZZER_PIN, 0);
    Buzzer_HIGH();
    /*
    digitalWrite(BUZZER_PIN, HIGH);
    delay(75);
    digitalWrite(BUZZER_PIN, LOW);
    delay(75);
    digitalWrite(BUZZER_PIN, HIGH);
    delay(75);
    */
  } else {
    WATER_CLASS = "ERROR";
    Serial.println("Water level Error");
    analogWrite(BUZZER_PIN, 255); // Turn off buzzer in case of error
  }

  // Debugging output
  Serial.print("Water Class: ");
  Serial.println(waterClass);
  Serial.print("Water Level Difference: ");
  Serial.println(diff);
}
void Buzzer_HIGH(){
  if(buzzer == true){
    analogWrite(BUZZER_PIN, 0);
  }
  else{
    analogWrite(BUZZER_PIN, 255);
  }
}


/**
 * Converts microseconds to centimeters for the ultrasonic sensor.
 * @param microseconds Time in microseconds
 * @return Distance in cm
 */
long microsecondsToCentimeters(long microseconds) {
  return microseconds / 29 / 2;
}

/**
 * Reads temperature and humidity from the DHT sensor and updates global variables.
 */
void updateTemperatureAndHumidity() {
  float humidity = dht.readHumidity();
  float temperature = dht.readTemperature();

  if (!isnan(humidity) && !isnan(temperature)) {
    humi = humidity;
    temp = temperature;
    Serial.print("Humidity: ");
    Serial.print(humidity);
    Serial.print(" %\tTemperature: ");
    Serial.print(temperature);
    Serial.println(" °C");
  } else {
    Serial.println("Failed to read from DHT sensor");
  }
}

/**
 * Calculates RPM based on pulse counts and updates global variables.
 */
void updateRPM() {
  unsigned long currentMillis = millis();
  IR_SENSOR_V = digitalRead(IR_SENSOR);

  float speed = 0;
  if (currentMillis - previousMillis >= MEASUREMENT_INTERVAL) {
    previousMillis = currentMillis;

    noInterrupts();                // Disable interrupts temporarily
    int pulses = pulseCount;       // Capture pulse count
    pulseCount = 0;                // Reset the pulse counter
    interrupts();                  // Re-enable interrupts

    // RPM calculation
    float rpm = (pulses / (float)PULSES_PER_REV) * 60;

    // Assuming you know the radius (in meters) of the object
    float radius = 0.03;  // Example: radius = 0.1 meters (10 cm)
    float circumference = 2 * PI * radius; // Circumference of the object

    // Convert RPM to speed in m/s
    speed = (rpm * circumference) / 60;

    Serial.print("Speed: ");
    Serial.print(speed);
    Serial.println(" m/s");
  }

  if(IR_SENSOR_V == 0){
    WIND = String(speed) + "m/s" + " Front";
  }
  else{
    WIND = String(speed) + "m/s" + " Back";
  }
}

/**
 * Interrupt handler for IR sensor pulse counting.
 */
void countPulses() {
  pulseCount++;
}

void volume(){
  int WATER_S_LV1_V = digitalRead(WATER_S_LV1);
  int WATER_L_LV1_V = digitalRead(WATER_L_LV1);
  int WATER_L_LV2_V = digitalRead(WATER_L_LV2);
  
  if(WATER_S_LV1_V == 0){
    WATER_S_LV1_V = 1;

  }
  if(WATER_L_LV1_V == 0){
    WATER_L_LV1_V = 1;

  }
  if(WATER_L_LV2_V == 0){
    WATER_L_LV2_V = 1;

  }
  
  // ตรวจสอบสถานะเซ็นเซอร์
  if (WATER_S_LV1_V == 0 && WATER_L_LV1_V == 0 && WATER_L_LV2_V == 0) {
    RAIN_CLASS = "No Rain";
    RAIN_LV = 0;
  } 
  else if (WATER_S_LV1_V == 1 && WATER_L_LV1_V == 0 && WATER_L_LV2_V == 0) {
    RAIN_CLASS = "Low Rain";
    RAIN_LV = 0;
  } 
  else if (WATER_S_LV1_V == 1 && WATER_L_LV1_V == 1 && WATER_L_LV2_V == 0) {
    RAIN_CLASS = "Medium Rain";

  }
  else if (WATER_S_LV1_V == 0 && WATER_L_LV1_V == 1 && WATER_L_LV2_V == 0) {
    RAIN_CLASS = "Medium Rain";
  }
  else if (WATER_S_LV1_V == 1 && WATER_L_LV1_V == 1 && WATER_L_LV2_V == 1) {
    RAIN_CLASS = "High Rain";
  }

  if (WATER_L_LV1_V == 1) {
    if (startTime == 0) {
      startTime = millis(); // บันทึกเวลาที่ WATER_L_LV1_V == 1
    }
  }

  unsigned long elapsedTime = 0; // Replace `time` with `elapsedTime`
// Other code remains unchanged

  if (startTime > 0 && WATER_L_LV2_V == 1) {
    elapsedTime = millis() - startTime; // Calculate elapsed time
    startTime = 0; // Reset start time
    RAIN_LV = 10 / elapsedTime / 1000;
    WATER_TIME = 5724 / RAIN_LV;

    if (!isTiming) {
        intervalStart = millis(); // Start 10-second interval
        isTiming = true;
    }
  }
/*
  if (isTiming) {
    unsigned long currentInterval = millis() - intervalStart;

    // ตรวจสอบว่ายังอยู่ในช่วง 10 วินาทีหรือไม่
    if (currentInterval <= 5000) {
      // ฟังก์ชัน volume() ทำงานปกติในช่วงนี้
      //Serial.print("Within 10 seconds. Elapsed: ");
      Serial.print(currentInterval);

    } else {
      isTiming = false; // ครบ 10 วินาทีแล้ว

    }
  }*/
}
void onBuzzerChange()  {
  // Add your code here to act upon Buzzer change
}



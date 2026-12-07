#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <SPI.h>
#include <SD.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <MFRC522.h>

#define RFID_SS  16
#define RFID_RST  14
#define BUTTON 13

// use (ctr + /) if you want to do some StRaNgE testing hehehehe
// |= to set
// &= to check/test
// &= ~ to clear

const uint8_t Bin_Occupied = 1<<0;
const uint8_t Bin_TooHot = 1<<1;
const uint8_t Bin_Help = 1<<2; //placing a 1 in the <<_x_ position 7,6,5 ect

uint8_t status = 00000000;
uint8_t lastStatus;
int c;

// // String lastStatus = "";

// //only for some strange testing, the real inputs/variables would be used when in the real enviroment
// const bool occupied = roomStatus;
// const float temp = average_temp;
// volatile bool help = false;

const unsigned long Debounce_time = 50;

volatile unsigned long lastInterrupt = 0;

MFRC522 rfid(RFID_SS, RFID_RST);

#define SD_CS 5
File logFile;

String authorizedUIDs[] = {"D0 84 39 5F", "53 0C 98 56", "FE 97 F6 05"}; //authorized UIDs
int numAuthorized = 3; //number of authorized UIDs

bool roomStatus = false; //creating a flag to determine the status of the room
String lastUID = "";
unsigned long lastScanTime = 0;

#define GREEN_LED 25
#define RED_LED   26
#define BUZZER    27

unsigned long ledStartTime = 0;
unsigned long ledDuration = 750; // Total of two on periods and single off period in between

#define POT_PIN 34 // potentiometer wiper input
#define FAN_PIN 33 // fan output

float setPoint; // creating a variable called "setPoint"

// from lab 12: ADC and DAC
const int PWM_FREQ = 5000; // PWM frequency (Hz)
const int PWM_RES = 12; // 12 bits: duty 0 – 4095
const int PWM_CH = 0; // Channel set to 0

// from lab 7: Introduction to ESP32 Wi-Fi Access Points and Web Servers"
const char* ssid = "SAI Connect"; // creating the SSID for the ESP32 AP
const char* password = "password123"; // password to connect to the network
WebServer server(80); // creating an object "server" that receives requests on TCP port 80 (HTTP)

int potValue; // creating a variable called "potValue"
int fanDuty; // creating a variable called "fanDuty"

// from lab 6: Environmental Monitoring Using I2C Sensors and OLED Displays
Adafruit_BMP280 bmp; // creating an object called "bmp"

#define TOUCH_PIN 32

// OLED values, pins, object (till line 38) - Lab 8 [#]
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

#define OLED_DC 12  // OLED needs its own MISO to avoid blocking other devices
#define OLED_RESET 4
#define OLED_CS 17
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &SPI, OLED_DC, OLED_RESET, OLED_CS);

unsigned long programStart;

// Touch interrupt code taken from Lab 10 [#]
// Lines 33, 53, 66-67, 71-79, 272, 275, 297-300 (numbers to fix)
const int TOUCH_THRESHOLD = 31;

const int num_readings = 10;
float temp_readings[num_readings];
int temp_count = 0;     // Used to cycle through array positions
float average_temp = 0;

// Periodic temperature reading concept taken from Lab 9 [1]
// Reused for OLED idle timer
// Lines 63-64, 68, 102, 270, 284, 304 (numbers to fix)
unsigned long tempReadInterval = 2000;  // In ms
unsigned long lastTempReadTime;     // Will store value from millis()

volatile bool touchFlag = false;        // raised by the ISR on a touch
volatile unsigned long lastTouchTime = 0;
unsigned long touchIdleInterval = 30000;
bool screenOff = false;

typedef void (*Callback)();
Callback touchCallback;

// // void changeTest(){
// //   if (!lastStatus == status){
// //     Serial.println("the current status in binary:");
// //     Serial.println(status, BIN);
// //   }
// // }

// void statusByte(int c){

//   switch (c) {
//   case 0:
//    if (occupied == true){
//       status |= Bin_Occupied;
      
//     }
//     else{
//       status &= ~Bin_Occupied;
   
//     }
//     break;

//   case 1:
//     if (temp > 80){
//       status |= Bin_TooHot;
    
//     }
//     else{
//       status &= ~Bin_TooHot;

//     }
//     break;
    
//   case 2:
//     if (help == true){
//       status |= Bin_Help;
  
//     }
//     else{
//       status &= ~Bin_Help;
      
//     }
//     break;
//   }
// }


// void interuptHandler(){
//   if (millis() - lastInterrupt > 200){ //debounce stuff

//     lastInterrupt = millis();
//     help = true;
//     //Serial.println(status, BIN); this line corrupts the thingy for sm reason
//   }

// }

void IRAM_ATTR touch_ISR() {
  if (millis() - lastTouchTime > 1000) {
    lastTouchTime = millis();
    touchFlag = true;       // raise the flag for loop()
  }
}

void touchDetected() {
    Serial.println("Touch. OLED ON");   // For debugging
    display.ssd1306_command(SSD1306_DISPLAYON);  // GitHub Issue [#]
    screenOff = false;
}

// getUID() turns the card's UID bytes into text
String getUID()
{
  String uid = "";
  for (byte i = 0; i < rfid.uid.size; i++)
  {
    if (rfid.uid.uidByte[i] < 0x10)
    {
     uid = uid + "0";
    }
    uid = uid + String(rfid.uid.uidByte[i], HEX);
    if (i < rfid.uid.size - 1)
    {
      uid = uid + " ";
    }
  }
  uid.toUpperCase();
  return uid;
}

void UIDLog() {
    unsigned long time = millis() - programStart;

    logFile = SD.open("/library_log.csv", FILE_APPEND);
    
    logFile.print(time);
    logFile.print(",");

    if (roomStatus) {
        logFile.print("Check-in");
    }
    else {
        logFile.print("Check-out");
    }

    logFile.print(",");
    logFile.println(lastUID);

    logFile.close();

}

//if card is authorized toggle the rooms status between in use or empty
void toggleRoomStatus(){
  roomStatus = !roomStatus;

  if (!roomStatus)
  {
    Serial.println("Room empty, waiting for Valid UID...");
    digitalWrite(GREEN_LED, HIGH);
  }
  else
  {
    Serial.println("Room entered");
    digitalWrite(GREEN_LED, LOW);
  }
}

// String lastStatus = "";

//only for some strange testing, the real inputs/variables would be used when in the real enviroment
const bool occupied = roomStatus;
const float temp = average_temp;
volatile bool help = false;

// void changeTest(){
//   if (!lastStatus == status){
//     Serial.println("the current status in binary:");
//     Serial.println(status, BIN);
//   }
// }

void statusByte(int c){

  switch (c) {
  case 0:
   if (roomStatus == true){
      status |= Bin_Occupied;
      
    }
    else{
      status &= ~Bin_Occupied;
   
    }
    break;

  case 1:
    if (average_temp > 27){
      status |= Bin_TooHot;
    
    }
    else{
      status &= ~Bin_TooHot;

    }
    break;
    
  case 2:
    if (help == true){
      status |= Bin_Help;
  
    }
    else{
      status &= ~Bin_Help;
      
    }
    break;
  }
}

void interuptHandler(){
  if (millis() - lastInterrupt > 200){ //debounce stuff

    lastInterrupt = millis();
    help = true;
    //Serial.println(status, BIN); this line corrupts the thingy for sm reason
  }

}

//determining if a card is authorized or not
bool isAuthorized(String uid)
{
  for (int i = 0; i < numAuthorized; i++)
  {
  if (uid == authorizedUIDs[i])
    {
      return true;
    }
  }
  return false;
}

// if the cards UID is not authorized then flash the red LED
void NotAuthorized(){

  Serial.println("You are not authorized to enter this room!");

  digitalWrite(RED_LED, HIGH);
  ledStartTime = millis();
}

void onCardScanned(String uid)
{
  // Ignore same card if rescanned within 1.5s since last scan
  if (uid == lastUID && millis() - lastScanTime < 1500) {
    Serial.println("Repeat ignored");
    return;  // Exits onCardScanned early
  }

  lastUID = uid;
  lastScanTime = millis();

  Serial.print("Card UID: ");
  Serial.println(uid);

  if (isAuthorized(uid))
  {
    toggleRoomStatus();
    UIDLog();
  }
  else
  {
    NotAuthorized();
  }
}

// from lab 11: Arrays, Loops, JSON (Although values are changed)
void handleRoot()
{
    JsonDocument data; // creating a JSON document called "data"
    // JSON "key" followd by "value" stored in the "data" document
    data["Room Status"] = roomStatus;
    data["Average Temperature"] = average_temp;
    data["Fan Level"] = fanDuty / 4095.0 * 100;
    data["Status Byte"] = String(status, BIN);

    // from lab 7: Introduction to ESP32 Wi-Fi Access Points and Web Servers
    String output; // creating a string object called "output"
    serializeJson(data, output); // turns the "data" document to plain text (string = text)
    server.send(200, "application/json", output); // server sends back the HTTP status (200 = OK), the data type (JSON in this case), and the serialized string
}

void readTemp() {
    lastTempReadTime = millis();

    temp_readings[temp_count] = bmp.readTemperature();  // Saves reading to current array position

    
    if (temp_count == 9)  // Once reaches end of array, starts saving readings from beginning again
    {
        temp_count = 0;
    }
    else {
        temp_count ++;
    }
}

void calAvgTemp() {
    float total_temp = 0;
    
    for (int i = 0; i < 10; i++) // Add up the values of the array
    {
        total_temp += temp_readings[i];
    }

    if (temp_readings[9] == 0)  // During first array fill
    {
        average_temp = total_temp / temp_count; // Uses temp_count for correct # of non-zero values in array/total_temp
    }
    else {
        average_temp = total_temp / num_readings;  // Divides by # of values held by array
    }
}

void fanPWM(float tempValue) // fan control function and storing a parameter called "tempValue"
{
    setPoint = potValue / 4095.0 * 5 + 20; // converting binary to temperature between 20 and 25 degrees

    // if the difference is negative, the fan is OFF
    if (tempValue - setPoint <= 0)
    {
        fanDuty = 0;
    }
    // if the difference is above 5 degrees, the fan is completely ON
    else if (tempValue - setPoint >= 5)
    {
        fanDuty = 4095;
    }
    // if the difference is between 0 and 5 degrees, divide the difference by 5 to find the duty cycle, then turn it to a 12-bit value
    else
    {
        fanDuty = (tempValue - setPoint) / 5.0 * 4095;
    }

    ledcWrite(PWM_CH, fanDuty); // writing the PWM

    // printing the set point and duty cycle on the serial monitor
    Serial.print("Set Point = ");
    Serial.print(setPoint);
    Serial.println(" C");
    Serial.print("Duty cycle = ");
    Serial.print(fanDuty / 4095.0 * 100);
    Serial.println(" %");
}

void statusToOLED() {
    // Display functions from Lab 8 [#] (here and anywhere else)
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    display.setCursor(0, 0);
    display.println("Room status");
    display.drawLine(0, 10, 127, 10, SSD1306_WHITE);
    
    display.setCursor(0, 16);
    display.print("Temp.: ");
    display.print(average_temp);
    display.println(" C");
    display.print("Fan Level: ");
    display.print(fanDuty / 4095.0 * 100);
    display.println(" %");
    display.display();
}

void helpLog() {
    unsigned long time = millis() - programStart;

    File logFile = SD.open("library_log.csv", FILE_WRITE);
    if (logFile) {
        logFile.print(time);
        logFile.print(",");
        logFile.print("Help request");
        logFile.print(",");
        logFile.println(lastUID);

        logFile.close();
    }
}

void setup() {
    pinMode(BUTTON, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(BUTTON), interuptHandler, FALLING);

    Serial.begin(115200);
    Wire.begin();
    SPI.begin();
    Serial.println("Program Started"); // defines the start of the program
    
    programStart = millis();

    rfid.PCD_Init();
    delay(10);
    rfid.PCD_DumpVersionToSerial();
    Serial.println("Tap a card...");

    pinMode(GREEN_LED, OUTPUT);
    pinMode(RED_LED, OUTPUT);

    // // from lab 12: ADC and DAC
    analogReadResolution(12); // setting the ADC resolution to 12-bits

    pinMode(POT_PIN, INPUT); // defining POT_PIN as an input
    pinMode(FAN_PIN, OUTPUT); // defining the fan pin as an output

    ledcSetup(PWM_CH, PWM_FREQ, PWM_RES); // setting up the PWM channel
    ledcAttachPin(FAN_PIN, PWM_CH); // connecting the PWM pin to the fan's pin
    // // ledcAttach(FAN_PIN, PWM_FREQ, PWM_RES); // from lab 12: ADC and DAC

    // BMP Initialization taken from Lab 7 [#]
    if(bmp.begin(0x76)) {
        Serial.println("BMP280 Found");
    }
    else {
        Serial.println("BMP280 Not Found");
    }

    if (SD.begin(SD_CS)) {
        Serial.println("SD Card Found");
    }
    else {
        Serial.println("SD Card Not Found");
    }

    pinMode(OLED_CS, OUTPUT);
    pinMode(RFID_SS, OUTPUT);
    pinMode(SD_CS, OUTPUT);

    digitalWrite(RFID_SS, HIGH);
    digitalWrite(SD_CS, HIGH);
    digitalWrite(OLED_CS, HIGH);

    logFile = SD.open("/library_log.csv", FILE_WRITE);

    logFile.println("SEP=,");  // To fix Excel not using commas with some regional settings
    logFile.print("Time");
    logFile.print(",");
    logFile.print("Event");
    logFile.print(",");
    logFile.println("UID");

    logFile.close();

    // from lab 7: Introduction to ESP32 Wi-Fi Access Points and Web Servers
    server.on( "/data", handleRoot ); // defining the URL path (in this case, it will be "HTTP://192.168.4.1/data") and callback void function that handles the request

    // from lab 7: Introduction to ESP32 Wi-Fi Access Points and Web Servers
    WiFi.softAP(ssid, password); // setting the ESP32 to AP mode
    // printing the IP address of the ESP32 on the serial monitor
    Serial.print("IP Address: ");
    Serial.println(WiFi.softAPIP());

    server.begin(); // initializing the web server
    Serial.println("Web Server Started"); // defining the initialization of the web server
    
    // Display Intialization
    display.begin(SSD1306_SWITCHCAPVCC);

    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    display.setCursor(0, 0);
    display.println("Room status");
    display.drawLine(0, 10, 127, 10, SSD1306_WHITE);
    display.setCursor(0, 16);
    display.println("Initializing...");
    display.display();
    lastTouchTime = millis();  // To keep OLED from turning off immediately

    digitalWrite(GREEN_LED, HIGH);  
    digitalWrite(RED_LED, LOW);

    touchAttachInterrupt(TOUCH_PIN, touch_ISR, TOUCH_THRESHOLD);

    // Callbacks
    touchCallback = touchDetected;
}

void loop() {
    
    potValue = analogRead(POT_PIN); // reading the potentiometer value
    //Serial.print("pot: "); // printing "pot: " on the serial monitor
    //Serial.println(potValue); // printing the potentiometer value on the serial monitor

    // Card detection
    if (rfid.PICC_IsNewCardPresent() == true && rfid.PICC_ReadCardSerial() == true)
    {
        String uid = getUID();
        onCardScanned(uid);
        rfid.PICC_HaltA();
        rfid.PCD_StopCrypto1();
    }

    if (millis() - lastTempReadTime >= tempReadInterval) {
        readTemp();
        calAvgTemp();
        fanPWM(average_temp); // calling the fanPWM function with "average_temp" as the argument, turning "tempValue" to "average_temp"
        if (screenOff == false) {
          statusToOLED();  
        }
    }

    // if/else if chain for double blink
    if (millis() - ledStartTime >= ledDuration) {
        digitalWrite(RED_LED, LOW);
    }
    else if (millis() - ledStartTime >= (2 * ledDuration / 3) && ledStartTime != 0) // ledStartTime != 0 prevents accidental blink on program boot up
    {
        digitalWrite(RED_LED, HIGH);
    }
    else if (millis() - ledStartTime >= (ledDuration / 3)) {
        digitalWrite(RED_LED, LOW);
    }

    /* Threshold testing, uncomment when calibration needed
    Serial.println(touchRead(TOUCH_PIN));
    delay(500); */

    if (touchFlag == true) {
        touchFlag = false;
        touchCallback();
    }

    // // from lab 7: Introduction to ESP32 Wi-Fi Access Points and Web Servers
    // server.handleClient(); // checks for web requests

    if (millis() - lastTouchTime >= touchIdleInterval) // Display turned off after idle period (no touch)
    {
        display.ssd1306_command(SSD1306_DISPLAYOFF);  // GitHub Issue [#]
        screenOff = true;
    }
    //more strange testing
    // HELP(help);
    // if (help ==false){
  
  if (help == true){ //checks to see if the help bit is turned on through the bitwise AND, if the help bit is turned on the we recieve a 100 thats  logicaly NOTed and becuame as 0 and the fucntion doesd nothing and goes to the other function, however if the help bit isnt turned on than the function gives a 000 NOTed into a 1 so the statment is true and the if contineues
    statusByte(0);
    statusByte(1);
    statusByte(2);
    Serial.println("Current status in binary:");
    Serial.println(status, BIN);

    // server.on( "/data", handleRoot ); // defining the URL path (in this case, it will be "HTTP://192.168.4.1/data") and callback void function that handles the request

    help = false;
    // status ^= Bin_Help;// toggles the 1xx to 0xx and the other way around
   
  }

    if (help == true){
    help = false; // without this th e code gets stuck true and kill itself

    
  }

  // from lab 7: Introduction to ESP32 Wi-Fi Access Points and Web Servers
    server.handleClient(); // checks for web requests

}

//source to help with the toggleing: https://stackoverflow.com/questions/4916751/how-to-switch-between-2-function-sets-in-c

// Sources for interrupt below
//https://forum.level1techs.com/t/c-8-bit-bytes-portability-and-self-documenting-code/137638
//lab 10
//lab 3
//https://www.youtube.com/watch?v=vXZ0_oTylQg
//https://stackoverflow.com/questions/19045184/combined-bit-and-logical-operators-in-c  for the bitwise mixed with logical in loop
//https://docs.arduino.cc/language-reference/en/functions/communication/serial/print/  how to print a value in binary
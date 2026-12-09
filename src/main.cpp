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
#define BUTTON 2

// use (ctr + /) if you want to do some StRaNgE testing hehehehe
// |= to set
// &= to check/test
// &= ~ to clear

const uint8_t Bin_Occupied = 1<<0; //[16] lecute 2 bitwise opperators, slide 35
const uint8_t Bin_TooHot = 1<<1;
const uint8_t Bin_Help = 1<<2; //placing a 1 in the <<_x_ position 7,6,5 ect

uint8_t status = 00000000;
uint8_t lastStatus;
int c;

const unsigned long Debounce_time = 50;

volatile unsigned long lastInterrupt = 0;

const unsigned long helpExpire = 10000;
unsigned long helpStartTime = 0;

//[1] RFID lab 9
//lines 39, 49, 131-148, 241-151, 262-285, 513-520
MFRC522 rfid(RFID_SS, RFID_RST);

// SD card code taken from Lab 5 [10]
// Lines 42, 152, 401, 451-456, 459 and all logFile.cmds
#define SD_CS 5
File logFile;

String authorizedUIDs[] = {"D0 84 39 5F", "53 0C 98 56", "FE 97 F6 05"}; //authorized UIDs
int numAuthorized = 3; //number of authorized UIDs

bool roomStatus = false; //creating a flag to determine the status of the room
String lastUID = "";
unsigned long lastScanTime = 0;

#define GREEN_LED 25
#define RED_LED   26

unsigned long ledStartTime = 0;
const unsigned long ledDuration = 750; // Total of two on periods and single off period in between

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

// OLED values, pins, object (till line 87) - Lab 8 [11]
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

#define OLED_DC 12  // OLED needs its own MISO to avoid blocking other devices
#define OLED_RESET 4
#define OLED_CS 17
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &SPI, OLED_DC, OLED_RESET, OLED_CS);

unsigned long programStart;   // Used for proper time calculation in log

// Touch interrupt code taken from Lab 10 [8]
// Lines 78, 93, 106-107, 111-120, 500, 503, 549-552
const int TOUCH_THRESHOLD = 31;

const int num_readings = 10;
float temp_readings[num_readings];
int temp_count = 0;     // Used to cycle through array positions
float average_temp = 0;

// Periodic temperature reading concept taken from Lab 9 [1]
// Reused for OLED, LED blink and help timers
// Lines 34-35, 54-55, 103-104, 303, 494, 522, 534, 537, 541, 554, 571, 578
const unsigned long tempReadInterval = 2000;  // In ms
unsigned long lastTempReadTime;

volatile bool touchFlag = false;        // raised by the ISR on a touch
volatile unsigned long lastTouchTime = 0;   // Used to restrict touches to 1/s
const unsigned long touchIdleInterval = 30000;   // Time after which OLED turns off
bool screenOff = false;

typedef void (*Callback)();
Callback touchCallback;

// Touch ISR
void IRAM_ATTR touch_ISR() {
  if (millis() - lastTouchTime > 1000) {
    lastTouchTime = millis();
    touchFlag = true;       // raise the flag for loop()
  }
}

// Touch Event Handler: Wakes OLED
void touchDetected() {
  Serial.println("Touch. OLED ON");   // For debugging
  display.ssd1306_command(SSD1306_DISPLAYON);  // GitHub Issue 106 [12]
  screenOff = false;
}

// getUID() turns the card's UID bytes into text
//[1] lab 9 RFID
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
    
  logFile.print((float)time / 1000); // Current time in seconds
  logFile.print(",");

  // Determining whether event was a check-in or out based on curent roomStatus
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

//only for some strange testing, the real inputs/variables would be used when in the real enviroment
const bool occupied = roomStatus;
const float temp = average_temp;
volatile bool help = false;

void statusByte(int c){

  switch (c) { //[16] lecture 2 bitwise opperators slide 37
  case 0:
   if (roomStatus == true){
      status |= Bin_Occupied;
      
    }
    else{
      status &= ~Bin_Occupied;
   
    }
    break;

  case 1:
    if (average_temp - setPoint >= 5){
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

//if card is authorized toggle the rooms status between in use or empty
void toggleRoomStatus(){
  roomStatus = !roomStatus;
  statusByte(0);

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
//[1] lab 9 RFID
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

void onCardScanned(String uid) //[1] lab 9 RFID
{
  // Ignore same card if rescanned within 1.5s since last scan
  if (uid == lastUID && millis() - lastScanTime < 1500) {
    Serial.println("Repeat ignored");
    return;  // Exits onCardScanned early
  }
//[15] was used to figure out how to swap between 2 functions using a bool flag
  lastUID = uid;
  lastScanTime = millis();

  Serial.print("Card UID: ");
  Serial.println(uid);

  if (isAuthorized(uid)) //[15] Stack Overflow for the switching concept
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
  // Display functions from Lab 8 (here and anywhere else)
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(0, 0);
  display.print("Room information");
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);
    
  display.setCursor(0, 16);
  display.print("Status: ");

  // Printing room status based on bool value
  if (roomStatus) {
    display.println("Occupied");
  }
  else if (!roomStatus) {
    display.println("Free");
  }

  display.print("Status Byte: ");
  display.println(status, BIN);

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

  File logFile = SD.open("/library_log.csv", FILE_APPEND);
 
  logFile.print((float)time / 1000); // Current time in seconds
  logFile.print(",");
  logFile.print("Help request");
  logFile.print(",");
  logFile.println(lastUID);   // Also logs UID tied to help request

  logFile.close();

}

void setup() {
  pinMode(BUTTON, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(BUTTON), interuptHandler, FALLING);

  Serial.begin(115200);
  Wire.begin();
  SPI.begin();
  Serial.println("Program Started"); // defines the start of the program
    
  programStart = millis();

  rfid.PCD_Init(); //[1] lab 9 RFID 427-430
  delay(10);
  rfid.PCD_DumpVersionToSerial();
  Serial.println("Tap a card...");

  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);

  // from lab 12: ADC and DAC
  analogReadResolution(12); // setting the ADC resolution to 12-bits

  pinMode(POT_PIN, INPUT); // defining POT_PIN as an input
  pinMode(FAN_PIN, OUTPUT); // defining the fan pin as an output

  ledcSetup(PWM_CH, PWM_FREQ, PWM_RES); // setting up the PWM channel
  ledcAttachPin(FAN_PIN, PWM_CH); // connecting the PWM pin to the fan's pin
  // ledcAttach(FAN_PIN, PWM_FREQ, PWM_RES); // from lab 12: ADC and DAC

  // BMP Initialization taken from Lab 7 [9]
  if(bmp.begin(0x76)) {
    Serial.println("BMP280 Found");
  }
  else {
    Serial.println("BMP280 Not Found");
  }

  // SD Card Intialization
  if (SD.begin(SD_CS)) {
    Serial.println("SD Card Found");
  }
  else {
    Serial.println("SD Card Not Found");
  }

  // Setting up log file header
  logFile = SD.open("/library_log.csv", FILE_WRITE);

  logFile.println("SEP=,");  // To fix Excel not using commas with some regional settings - Reddit [13]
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

  // Setting up touch pin
  touchAttachInterrupt(TOUCH_PIN, touch_ISR, TOUCH_THRESHOLD);

  // Callback
  touchCallback = touchDetected;
}

void loop() {
    
  potValue = analogRead(POT_PIN); // reading the potentiometer value
  //Serial.print("pot: "); // printing "pot: " on the serial monitor
  //Serial.println(potValue); // printing the potentiometer value on the serial monitor

  // Card detection
  if (rfid.PICC_IsNewCardPresent() == true && rfid.PICC_ReadCardSerial() == true) //[1] lab 9 RFID
  {
    String uid = getUID();
    onCardScanned(uid);
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
  }

  // Recording temperature at set interval and updating fan and OLED accordignly
  if (millis() - lastTempReadTime >= tempReadInterval) {
    readTemp();
    calAvgTemp();
    fanPWM(average_temp); // calling the fanPWM function with "average_temp" as the argument, turning "tempValue" to "average_temp"
    statusByte(1);  // Updates status byte based on temperature
    if (screenOff == false) // Only write to OLED if it is on
    {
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

  if (millis() - lastTouchTime >= touchIdleInterval) // Display turned off after idle period (no touch)
  {
    display.ssd1306_command(SSD1306_DISPLAYOFF);  // GitHub Issue 106 [12]
    screenOff = true;
  }
  
  if (help == true){ //checks to see if the help bit is turned on through the bitwise AND, if the help bit is turned on the we recieve a 100 thats  logicaly NOTed and becuame as 0 and the fucntion doesd nothing and goes to the other function, however if the help bit isnt turned on than the function gives a 000 NOTed into a 1 so the statment is true and the if contineues
    helpStartTime = millis();
    // statusByte(0);
    // statusByte(1);
    statusByte(2);
    Serial.println("Current status in binary:");
    Serial.println(status, BIN);

    helpLog();

    help = false;
    // status ^= Bin_Help;// toggles the 1xx to 0xx and the other way around
  }

  if (help == true){
    help = false; // without this the code gets stuck true and kill itself
  }

  if (millis() - helpStartTime >= helpExpire) // Help request reset after timeout period
  {
    statusByte(2);
  }
  

  // from lab 7: Introduction to ESP32 Wi-Fi Access Points and Web Servers
  server.handleClient(); // checks for web requests
}

// BUTTON: 2, OLED res: 4, OLED D/C: 12, OLED CS: 17, OLED CLK: RFID SCK, OLED DIN: RFID MOSI, OLED VCC: 3.3V, BMP SDA: 21, BMP SCL: 22, POT: 34, RFID SDA: 16, RFID SCK: 18, RFID MOSI: 23, RFID MISO: 19, RFID RST: 14, TOUCH PIN: 32

//source to help with the toggleing: https://stackoverflow.com/questions/4916751/how-to-switch-between-2-function-sets-in-c

// Sources for interrupt below
//https://forum.level1techs.com/t/c-8-bit-bytes-portability-and-self-documenting-code/137638
//lab 10
//lab 3
//https://www.youtube.com/watch?v=vXZ0_oTylQg
//https://stackoverflow.com/questions/19045184/combined-bit-and-logical-operators-in-c  for the bitwise mixed with logical in loop
//https://docs.arduino.cc/language-reference/en/functions/communication/serial/print/  how to print a value in binary

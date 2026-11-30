#include <Arduino.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <SPI.h>
#include <Wire.h>

Adafruit_BMP280 bmp;

#define TOUCH_PIN 27

// OLED values, pins, object (till line 20) - Lab 8 [#]
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

#define OLED_DC 16
#define OLED_RESET 17
#define OLED_CS 5
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &SPI, OLED_DC, OLED_RESET, OLED_CS);

// Global variables

// Touch interrupt code taken from Lab 10 [#]
// Lines 11, 26, 39-40, 44-45, 47-52, 128, 131, 151-157
const int TOUCH_THRESHOLD = 31;

const int num_readings = 10;
float temp_readings[num_readings];
int temp_count = 0;     // Used to cycle through array positions
float average_temp = 0;

// Periodic temperature reading concept taken from Lab 9 [1]
// Reused for OLED idle timer
// Lines 36-37, 41, 48, 61, 138, 143 and 159
unsigned long tempReadInterval = 2000;  // In ms
unsigned long lastTempReadTime;     // Will store value from millis()

volatile bool touchFlag = false;        // raised by the ISR on a touch
volatile unsigned long lastTouchTime = 0;
unsigned long touchIdleInterval = 30000;
bool screenOff = false;

typedef void (*Callback)();
Callback touchCallback;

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

void readTemp() {
    lastTempReadTime = millis();

    // Saves reading to current array position
    temp_readings[temp_count] = bmp.readTemperature();

    // Once reaches end of array, starts saving readings from beginning again
    if (temp_count == 9){
        temp_count = 0;
    }
    else {
        temp_count ++;
    }
}

void calAvgTemp() {
    float total_temp = 0;
    // Add up the values of the array
    for (int i = 0; i < 10; i++) {
        total_temp += temp_readings[i];
    }
    average_temp = total_temp / num_readings;
}

void tempToOLED() {
    // Display cmds from Lab 8 [#] (here and anywhere else)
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
    display.display();
}

void setup() {
    Serial.begin(115200);
    Wire.begin();

    // BMP Initialization taken from Lab 7 [#]
    if(bmp.begin(0x76)) {
        Serial.println("BMP280 Found");
    }
    else {
        Serial.println("BMP280 Not Found");
    }
    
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

    touchAttachInterrupt(TOUCH_PIN, touch_ISR, TOUCH_THRESHOLD);

    // Callbacks
    touchCallback = touchDetected;
}

void loop() {
    // Wait until we have the first 10 readings before printing to OLED
    // Otherwise average temp. printed is inaccurate (takes 20s)
    while (temp_readings[9] == 0) {
        if (millis() - lastTempReadTime >= tempReadInterval) {
            readTemp();
        }  
    }

    if (millis() - lastTempReadTime >= tempReadInterval) {
        readTemp();
        calAvgTemp();
        if (screenOff == false) {
          tempToOLED();  
        }
    }
 
    /*Serial.println(touchRead(TOUCH_PIN));
    delay(500);     Threshold testing */

    if (touchFlag == true) {
        touchFlag = false;
        touchCallback();
    }

    if (millis() - lastTouchTime >= touchIdleInterval) {
        display.ssd1306_command(SSD1306_DISPLAYOFF);  // GitHub Issue [#]
        screenOff = true;
    }
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

#define POT_PIN 34 // potentiometer wiper input
#define FAN_PIN 16 // fan output

float setPoint; // creating a variable called "setPoint"
const int PWM_FREQ = 5000; // PWM frequency (Hz)
const int PWM_RES = 12; // 12 bits: duty 0 – 4095
const int PWM_CH = 0; // Channel set to 0

Adafruit_BMP280 bmp; // creating an object called "bmp"
const char* ssid = "SAI Connect"; // creating the SSID for the ESP32 AP
const char* password = "password123"; // password to connect to the network
WebServer server(80); // creating an object "server" that receives requests on TCP port 80 (HTTP)
float temperature; // creating a global variable called "temperature"
const int NUM_SAMPLES = 10; // creating an integer value that cannot be changed
float samples[NUM_SAMPLES]; // creating an array that can store 10 temperature readings
int potValue; // creating a variable called "potValue"
int fanDuty; // creating a variable called "fanDuty"
float average;

void takeSamples()
{
    // counter "i" is created, loop continues until statement is no longer true, counter is increased by 1 every loop
        for (int i = 0; i < NUM_SAMPLES; i++)
        {
            temperature = bmp.readTemperature(); // assigning the variable "temperature" a reading
            samples[i] = temperature; // temperature is stored in the array as long as the counter is under 10
            delay(50); // wait 50 ms before restarting the for loop
        }
}

void printSamples()
{
    // same condition as takeSamples(), but used for serial monitor output
        for (int i = 0; i < NUM_SAMPLES; i++)
        {
            Serial.print("samples[");
            Serial.print(i);
            Serial.print("] = ");
            Serial.println(samples[i]);
        }
}

float getAverage()
{
    float sum = 0; // creating and initializing an accumulator called "sum"

    for (int i = 0; i < NUM_SAMPLES; i++)
    {
        sum = sum + samples[i]; // as long as the for loop doesn't break, sum adds up the temperature readings
    }
    return (float)sum / NUM_SAMPLES; // divide the total sum with the number of samples to get the average
}

void handleRoot()
{
    JsonDocument data; // creating a JSON document called "data"
    // JSON "key" followd by "value" stored in the "data" document
        data["Room Status"] = "TBD";
        data["Average Temperature"] = average;
        data["Fan Level"] = fanDuty / 4095.0 * 100;
        data["Status Byte"] = "TBD";

    String output; // creating a string object called "output"
    serializeJson(data, output); // turns the "data" document to plain text (string = text)
    server.send(200, "application/json", output); // server sends back the HTTP status (200 = OK), the data type (JSON in this case), and the serialized string
}

void runMeasurement() // this function handles running the samples and serial monitor in loop
{
    temperature = bmp.readTemperature();
    takeSamples();
    printSamples();
    average = getAverage();

    Serial.print("Temperature: ");
    Serial.print(temperature);
    Serial.println(" C");
    Serial.print("Average: ");
    Serial.println(average);
    Serial.print("Fan Level: ");
    Serial.print(fanDuty / 4095.0 * 100);
    Serial.println(" %");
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

void setup()
{
    Serial.begin(115200); // start communication at 115200 baud rate
    Wire.begin(); // start I2C communication (between the ESP32 and BMP280 in this case)
    Serial.println("Program Started"); // defines the start of the program

    analogReadResolution(12); // setting the ADC resolution to 12-bits

    pinMode(POT_PIN, INPUT); // defining POT_PIN as an input
    pinMode(FAN_PIN, OUTPUT); // defining the fan pin as an output
    
    ledcSetup(PWM_CH, PWM_FREQ, PWM_RES); // setting up the PWM channel
    ledcAttachPin(FAN_PIN, PWM_CH); // connecting the PWM pin to the fan's pin

    // checking if the temperature sensor I2C communication works
        if(bmp.begin(0x76))
        {
            Serial.println("BMP280 Found");
        }
        else
        {
            Serial.println("BMP280 Not Found");
        }

    server.on( "/data", handleRoot ); // defining the URL path (in this case, it will be "HTTP://192.168.4.1/data") and callback void function that handles the request

    WiFi.softAP(ssid, password); // setting the ESP32 to AP mode
    // printing the IP address of the ESP32 on the serial monitor
        Serial.print("IP Address: ");
        Serial.println(WiFi.softAPIP());

    server.begin(); // initializing the web server
    Serial.println("Web Server Started"); // defining the initialization of the web server

}

void loop() // runs continuously
{
    float temp = bmp.readTemperature();

    potValue = analogRead(POT_PIN); // reading the potentiometer value
    Serial.print("pot: "); // printing "pot: " on the serial monitor
    Serial.println(potValue); // printing the potentiometer value on the serial monitor
    Serial.print("Temperature: "); // printing "Temperature: " on the serial monitor
    Serial.print(temp); // printing the temperature value on the serial monitor
    Serial.println(" C"); // printing the temperature unit on the serial monitor

    fanPWM(temp); // calling the fanPWM function with "temp" as the argument, turning "tempValue" to "temp"
    runMeasurement(); // calling the runMeasurement() function
    server.handleClient(); // checks for web requests

    delay(100); // wait 0.1 seconds before repeating loop
}
// end code


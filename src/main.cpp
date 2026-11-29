#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

#define POT_PIN 34

Adafruit_BMP280 bmp;
const char* ssid = "SAI Connect";
const char* password = "password123";
WebServer server(80);
float temperature;
const int NUM_SAMPLES = 10;
float samples[NUM_SAMPLES];
int potValue = analogRead(POT_PIN);

void takeSamples()
{
    for (int i = 0; i < NUM_SAMPLES; i++)
    {
        temperature = bmp.readTemperature();
        samples[i] = temperature;
        delay(50);
    }
}

void printSamples()
{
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
    float sum = 0;

    for (int i = 0; i < NUM_SAMPLES; i++)
    {
        sum = sum + samples[i];
    }
    return (float)sum / NUM_SAMPLES;
}

void handleRoot()
{
    JsonDocument data;

        data["Room Status"] = "TBD";
        data["Average Temperature"] = getAverage();
        data["Fan Level"] = potValue / 4095.0 * 100;
        data["Status Byte"] = "TBD";

    String output;
    serializeJson(data, output);
    server.send(200, "application/json", output);
}

void runMeasurement()
{
    temperature = bmp.readTemperature();
    takeSamples();
    printSamples();
    float average = getAverage();

    Serial.print("Temperature: ");
    Serial.print(temperature);
    Serial.println(" C");
    Serial.print("Average: ");
    Serial.println(average);
    Serial.print("Fan Level: ");
    Serial.print(potValue / 4095.0 * 100);
    Serial.println(" %");
}

void setup()
{
    Serial.begin(115200);
    Wire.begin();
    Serial.println("Program Started");

    analogReadResolution(12);

    pinMode(POT_PIN, INPUT);

    if(bmp.begin(0x76))
    {
        Serial.println("BMP280 Found");
    }
    else
    {
        Serial.println("BMP280 Not Found");
    }

    server.on( "/data", handleRoot );

    WiFi.softAP(ssid, password);
    Serial.print("IP Address: ");
    Serial.println(WiFi.softAPIP());

    server.begin();
    Serial.println("Web Server Started");

}

void loop()
{
    potValue = analogRead(POT_PIN);
    runMeasurement();
    server.handleClient();
    delay(1000);
}
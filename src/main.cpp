
#include <Arduino.h>
// Libraries
#include <SPI.h>
#include <MFRC522.h>

// Global variables
#define RFID_SS   5
#define RFID_RST  22

MFRC522 rfid(RFID_SS, RFID_RST);

String authorizedUIDs[] = {"D0 84 39 5F" , "4E 21 2F 06" , "53 0C 98 56"}; //authorized UIDs
int numAuthorized = 3; //number of authorized UIDs

//dedining LEDs
#define GREEN_LED 25
#define RED_LED   26
#define BUZZER    27


String lastUID = "";
unsigned long lastScanTime = 0;

bool roomStatus = false; //creating a flag to determine the status of the room

unsigned long ledStartTime = 0;
unsigned long ledDuration = 750; // Total of two on periods and single off period in between

// getUID() turns the card's UID bytes into text, for example "4A 1F 9C 02"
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
  // delay(1000);
}

// if the cards UID is not authorized then flash the red LED
void NotAuthorized(){

  Serial.println("You are not authorized to enter this room!");

  /*
  digitalWrite(RED_LED, HIGH);
  delay(250);

  digitalWrite(RED_LED, LOW);
  delay(250);
    
  digitalWrite(RED_LED, HIGH);
  delay(250);

  digitalWrite(RED_LED, LOW);
  delay(250); */

  digitalWrite(RED_LED, HIGH);
  ledStartTime = millis();
}

//checks to see if the UID of the card is authorized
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
  }
  else
  {
    NotAuthorized();
  }
}


void setup()
{
  Serial.begin(115200);
  Serial.println("Program Started");

  // RFID code
  SPI.begin();
  rfid.PCD_Init();
  delay(10);
  rfid.PCD_DumpVersionToSerial();
  Serial.println("Tap a card...");
  // digitalWrite(GREEN_LED, HIGH);

  // LED and buzzer code
  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);

  digitalWrite(GREEN_LED, HIGH);  
  digitalWrite(RED_LED, LOW);
}

void loop()
{
  // Card detection
  if (rfid.PICC_IsNewCardPresent() == true && rfid.PICC_ReadCardSerial() == true)
  {
    String uid = getUID();
    onCardScanned(uid);
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
  }

  // if/else if chain for double blink
  if (millis() - ledStartTime >= ledDuration) {
    digitalWrite(RED_LED, LOW);
  }
  else if (millis() - ledStartTime >= (2 * ledDuration / 3) && ledStartTime != 0)
  {
    digitalWrite(RED_LED, HIGH);
  }
  else if (millis() - ledStartTime >= (ledDuration / 3)) {
    digitalWrite(RED_LED, LOW);
  }

}


//source to help with the toggleing: https://stackoverflow.com/questions/4916751/how-to-switch-between-2-function-sets-in-c

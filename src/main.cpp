#include <Arduino.h>

#define BUTTON 33

// use (ctr + /) if you want to do some StRaNgE testing hehehehe
// |= to set
// &= to check/test
// &= ~ to clear

const uint8_t Flag_Occupied = 1<<0;
const uint8_t Flag_TooHot = 1<<1;
const uint8_t Flag_Help = 1<<2; //placing a 1 in the <<_x_ position 7,6,5 ect

uint8_t status = 00000000;

// String lastStatus = "";

//only for some strange testing, the real inputs/variables would be used when in the real enviroment
const bool occupied = false;
const float temp = 110;
volatile bool help = false;

const unsigned long Debounce_time = 50;

volatile unsigned long lastInterrupt = 0;

// void changeTest(){
//   if (!(lastStatus == status)){
//     Serial.println("the current status in binary:");
//     Serial.println(status, BIN);
//   }
// }

void Occupied (bool occupied){
  if (occupied == true){
    status |= Flag_Occupied;
    Serial.println ("Current status in binary:");
    Serial.println (status, BIN); // this prints the value of 'status' and then prints in in binary
  }
  else{
    status &= ~Flag_Occupied;
    Serial.println ("Current status in binary:");
    Serial.println (status, BIN);
  }
  
}

void HOT (float temp){
  if (temp > 80){
      status |= Flag_TooHot;
      Serial.println ("Current status in binary:");
      Serial.println (status, BIN);
    }
  else {
    status &= ~Flag_TooHot;
    Serial.println ("Current status in binary:");
    Serial.println (status, BIN);
  }
}

// void HELP (bool help){
//   if (help == true){
//     status |= Flag_Help;
//     Serial.println ("Current status in binary:");
//     Serial.println (status, BIN);
//   }
//   else{
//     status &= ~Flag_Help;
//     Serial.println ("Current status in binary:");
//     Serial.println (status, BIN);
//   }
// }

void interuptHandler(){
  if (millis() - lastInterrupt > 200){ //debounce stuff

    lastInterrupt = millis();
    help = true;
    //Serial.println(status, BIN); this line corrupts the thingy for sm reason
  }

}



void setup() {
  pinMode(BUTTON, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(BUTTON), interuptHandler, FALLING);
  Serial.begin(115200);
    //even more strange testing
      // // set too hot
      // status |= Flag_Occupied;
      // Serial.println ("Current status in binary:");
      // Serial.println (status, BIN);
      // status = status & ~Flag_Occupied;
      // Serial.println ("New status in binary:");
      // Serial.println (status, BIN);

      // // set Occupied
      // status |= Flag_TooHot;
      // Serial.println ("Current status in binary:");
      // Serial.println (status, BIN);
      // //status = status & ~Flag_TooHot;
      // Serial.println ("New status in binary:");
      // Serial.println (status, BIN);

      // set help
      // status |= Flag_Help;
      // Serial.println ("Current status in binary:");
      // Serial.println (status, BIN);
      // status = status & ~Flag_Help;
      // Serial.println ("New status in binary:");
      // Serial.println (status, BIN);


  
}

void loop() {
  //more strange testing
  // HELP(help);
  // if (help ==false){
  if (!(status & Flag_Help)){ //checks to see if the help bit is turned on through the bitwise AND, if the help bit is turned on the we recieve a 100 thats  logicaly NOTed and becuame as 0 and the fucntion doesd nothing and goes to the other function, however if the help bit isnt turned on than the function gives a 000 NOTed into a 1 so the statment is true and the if contineues
    HOT(temp);
    Occupied(occupied);
  }

  if (help == true){
     help = false; // without this the code gets stuck true and kill itself

    status ^= Flag_Help;// toggles the 1xx to 0xx and the other way around
    Serial.println("Current status in binary:");
    Serial.println(status, BIN);
  }


}

//sources:
//https://forum.level1techs.com/t/c-8-bit-bytes-portability-and-self-documenting-code/137638
//lab 10
//lab 3
//https://www.youtube.com/watch?v=vXZ0_oTylQg
//https://stackoverflow.com/questions/19045184/combined-bit-and-logical-operators-in-c  for the bitwise mixed with logical in loop
//https://docs.arduino.cc/language-reference/en/functions/communication/serial/print/  how to print a value in binary
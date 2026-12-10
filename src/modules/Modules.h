#ifndef SAK_MODULES_H
#define SAK_MODULES_H

/*
  Liste de tous les composants.
  Ajouter un composant = créer modules/MonComposant.h + une ligne ici.
  (Voir docs/AJOUTER_UN_COMPOSANT.md)

  Ce fichier ne doit être inclus que depuis main.cpp : chaque inclusion
  enregistre les types dans le registre.
*/

#include "Potentiometer.h"
#include "DigitalInput.h"
#include "DigitalOutput.h"
#include "PolyButton.h"
#include "Encoder.h"
#include "Touch.h"
#include "PWM.h"
#include "Servo.h"
#include "DCMotor.h"
#include "Stepper.h"
#include "LCD.h"
#include "OLED.h"
#include "MPU9250.h"
#include "Accelerometer.h"
#include "HeartBeat.h"
#include "SerialLine.h"
#include "RFID.h"
#include "UltraSonic.h"
#include "TempHumidity.h"
#include "Strip.h"
#include "Tone.h"

#endif

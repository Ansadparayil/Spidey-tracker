// Talks to the AMOLED panel over QSPI (SPI with four data wires).
#pragma once
#include <stdint.h>

bool displayBegin();
void displayShow(const uint16_t* canvas);      // doubles 233x233 to 466x466 and sends it
void displayBrightness(uint8_t level);
void displayTurn(float degrees);               // turns the whole picture clockwise
void displayToCanvas(int px, int py, int& x, int& y);   // where on the canvas is this screen pixel?

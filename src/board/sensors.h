// Touch (FT3168) and motion (QMI8658) chips. They share the two I2C wires.
#pragma once

void sensorsBegin();
bool touchRead(int& x, int& y);                    // true while a finger is down; screen pixels, 0-465
bool accelRead(float& ax, float& ay, float& az);   // in g

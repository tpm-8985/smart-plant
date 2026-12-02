#pragma once

// Initialize the 128x64 SSD1306 on Wire at address 0x3C.
void moistureDisplayBegin();

// Display a percentage from 0 to 100, or SENSOR FAULT for an invalid value.
void moistureDisplayShow(int moisture);

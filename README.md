# Cooking Diary - Final Project ##

## Project Summary

Cooking Diary is a toaster-shaped kitchen companion built on a LilyGo TTGO T-Display ESP32 with a joystick and an 8-LED NeoPixel stick. It pulls recipes from the free TheMealDB API and shows the ingredients and steps on the screen in a retro Mac-dialog style. You browse recipes by category (breakfast, lunch, dinner) with the joystick, and the NeoPixel shows each recipe's difficulty as a color. There is also a built-in cooking timer that counts down on the NeoPixel, draining from green to red as the time runs out. It was inspired by wanting cooking to feel like a small daily ritual you can actually see, wrapped in a cozy toaster shape.

Link to blog: [blog post](https://ceydat709.github.io/coms3930-design-documentation/modules/final-project.html)

## Project GIF
![Cooking Diary demo](images/demo.gif)

## Source Code & Installation Instructions
To recreate this project, you will need:

Hardware:
- LilyGo TTGO T-Display ESP32 (headers soldered)
- USB-C cable
- Breadboard (half or mini size)
- Joystick module (KY-023)
- Adafruit NeoPixel Stick (8 x 5050 RGB LEDs)
- Female-to-male jumper wires (at least 5) 
- 3 wires soldered to the NeoPixel pads
- 3D-printed toaster enclosure (STL files in `enclosure/`)

Other (decoration):
- Paint
- Tape 

### Wiring
- ESP32 3V3 → + rail, GND → – rail
- Joystick: VRx → 39, VRy → 32, SW → 33, +5V → 3V3, GND → GND
- NeoPixel: DIN → 15, +5V → 5V, GND → GND
<img width="761" height="392" alt="Screenshot 2026-12-18 at 2 37 31 AM" src="https://github.com/user-attachments/assets/01997d24-1109-4891-be02-e3ca519fbf07" />


### Setup
1. Download the Arduino IDE [here](https://www.arduino.cc/en/software)
2. Install the ESP32 boards by following the instructions [here](https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html)

### Install
1. Clone the GitHub repository
2. Open `cooking-diary/cooking-diary.ino` in the Arduino IDE
3. Install the required libraries from the Arduino Library Manager (Tools > Manage Libraries): `TFT_eSPI` (configured for the LilyGo T-Display), `ArduinoJson` (v7, by Benoit Blanchon), and `Adafruit NeoPixel`
4. Plug in your TTGO T-Display with the USB-C cable
5. Go to Tools > Board > esp32 and select `ESP32 Dev Module`
6. Go to Tools > Port and select the port your board is on
7. Click Upload to upload the sketch to your TTGO T-Display
8. Open the Serial Monitor at 115200 baud to watch it connect

### Config
The file in this repo is set to my own settings, so near the top of the sketch change:
- `ssid` / `password` to your WiFi network. If your WiFi is spotty or has sign-in issues, use a phone hotspot instead.
- No API key is needed. TheMealDB's free test key is the `1` in the `/api/json/v1/1/` endpoint URLs, already hardcoded in the sketch.

### 3D-printed Enclosure
The toaster has two parts in `enclosure/`:
- `toaster_body.stl` is the body with the display window, LED bar slot, joystick hole, USB-C cutout, and a wire slot under the USB-C
- `back_panel.stl` is a detachable back-panel to cover electronics

## How It Works
### Controls
- Home screen: press the joystick to open the menu
- Menu: joystick up/down to move, press to select (Breakfast, Lunch, Dinner, Timer). The close box in the top-left corner is the back button.
- Recipe view: joystick left/right for the next/previous recipe, up/down to scroll the ingredients and steps, press to go back
- NeoPixel: shows difficulty while browsing (green = easy, yellow = medium, red = hard), and glows pink when idle
- Timer: set the minutes with joystick up/down, press to start, and the 8 LEDs drain from green to red as time runs out


## References / Acknowledgments
- [TheMealDB API](https://www.themealdb.com/api.php)
- [TFT_eSPI library](https://github.com/Bodmer/TFT_eSPI)
- [ArduinoJson](https://arduinojson.org/)
- [Adafruit NeoPixel library](https://github.com/adafruit/Adafruit_NeoPixel)
- Retro interface inspired by classic Mac / System dialog boxes
- Claude (AI support mentioned on blog page)

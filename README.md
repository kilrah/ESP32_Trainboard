# ESP32 Trainboard

Simple PlatformIO project to display a Swiss train station departure board.  

![Demo image](https://github.com/kilrah/ESP32_Trainboard/blob/master/images/IMG_20260718_161126.jpg)

Data provided by http://transport.opendata.ch is streamed and filtered through the [ArduinoJSON](https://github.com/bblanchon/ArduinoJson) library and displayed using  [LovyanGFX](https://github.com/lovyan03/LovyanGFX).
Uses [WiFiManager](https://github.com/tzapu/WiFiManager) for initial network setup.

3 environments are provided supporting the 2.8" 320x240 [CYD](https://aliexpress.com/item/1005012722080589.html) "Cheap yellow display", its [7" 800x480 big brother](https://de.aliexpress.com/item/1005006625238405.html), and color composite video through any generic ESP32 board's DAC (GPIO25) for use with an analog TV/monitor.

## Usage
- Clone repo
- Open folder in Visual Studio Code 
- Install the PlatformIO extension if necessary
- Choose the desired environment and port the device is connected to
- Upload
- Connect to the "Trainboard" Wi-Fi network
- Navigate to http://192.168.4.1
- Enter your Wi-Fi credentials
- Display should start the default station
- BOOT button (GPIO0) changes station, current station is stored using standard `Preferences` and reloaded on subsequent uses.

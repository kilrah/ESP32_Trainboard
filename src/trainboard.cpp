#include <LovyanGFX.hpp>
#if defined(DISPLAY_SUNTON_8048S070)
  #include <lgfx_user/LGFX_Sunton_ESP32-8048S070.h>
#elif defined(DISPLAY_CRT)
  #include "crt.h"
#elif defined(DISPLAY_CYD)
  #include <lgfx_ESP32_2432S028.h>
#endif
#include "trainboard.h"
#include "fonts.h"
#include "WiFi.h"
#include <HTTPClient.h>
#include <ArduinoJSON.h>
#include <elapsedMillis.h>
#include <Button.h>
#include <Preferences.h>
#include <WiFiManager.h>

// Data source
// Find station IDs at e.g. http://transport.opendata.ch/v1/locations?query=Zurich
const char* DATA_URL = "http://transport.opendata.ch/v1/stationboard";

// Station list
const int stationListLen = 5;
const char* stationList[stationListLen] = {"8504134", "8501120", "8507000", "8503000", "8505000"};

// Button pin to switch station
const int BUTTON_PIN = 0;

// Config
const char* ntpServer  = "europe.pool.ntp.org";
const uint32_t GMT_OFFSET = 3600;
const uint32_t DAYLIGHT_OFFSET = 3600;
const uint32_t REFRESH_INTERVAL_S = 60;
const uint16_t DELAYED_COLOR = 0xCA8A;

// Fonts
static const lgfx::U8g2font helvR14_tf(u8g2_font_helvR14_tf);
static const lgfx::U8g2font helvR18_tf(u8g2_font_helvR18_tf);

// Graphics placement
#if defined(GRAPHICS_800x480)
  // 800x480 7" LCD
  const bool display_trainid = true;
  const int line_count = 17;
  const int clock_separator_x = 800-100;
  const int title_line_height = 40;
  const int pos_station_y = 6;
  const int pos_station_x = 10;
  const int pos_clock_x = 800-95;
  const int row_height = 25;
  const int first_line_y = 42;
  const int time_column_x = 5;
  const int after_time_separator_x = time_column_x + 90;
  const int trainid_column_x = after_time_separator_x + 4;
  const int after_trainid_separator_x = after_time_separator_x + 110;
  const int destination_column_x = after_trainid_separator_x + 4;
  const int after_destination_separator_x = clock_separator_x;
  const int platform_column_x = after_destination_separator_x + 4;
  const int frame_bottom = first_line_y+(line_count*row_height)-1;
  const unsigned int max_dest_length = 42; // More than the API supplies anyway
#elif defined(GRAPHICS_320x240)
  const bool display_trainid = false;
  const int trainid_column_x = 0;
  const int line_count = 8;
  const int clock_separator_x = 200;
  const int title_line_height = 39;
  const int pos_station_y = 5;
  const int pos_station_x = 10;
  const int pos_clock_x = 215;
  const int row_height = 25;
  const int first_line_y = 42;
  const int time_column_x = 4;
  const int after_time_separator_x = time_column_x + 80;
  const int after_trainid_separator_x = after_time_separator_x; // Dummy for missing trainid column
  const int destination_column_x = after_time_separator_x + 4;
  const int platform_column_x = 265;
  const int after_destination_separator_x = platform_column_x-5;
  const int frame_bottom = first_line_y+(line_count*row_height)-1;
  const unsigned int max_dest_length = 19;
#endif

// Globals
LGFX display;
JsonDocument doc;
JsonDocument filter;
JsonObject filter_stationboard_0;
JsonObject filter_stationboard_0_stop;
elapsedMillis dataRefresh;
Button btn(BUTTON_PIN);
int selectedStation;
Preferences prefs;
WiFiManager wm;

void setup(void)
{
  Serial.begin(115200);
  btn.begin();

  // Load saved station list index
  prefs.begin("trainboard");
  selectedStation = prefs.getInt("selectedStation", 0);
  // Check for overflow
  if(selectedStation >= stationListLen || selectedStation < 0)
    selectedStation = 0;

  // Init display and connect to Wi-Fi, open AP if no saved credentials
  display.init();
  display.setFont(&helvR14_tf);
  display.println("Connecting...");
  wm.autoConnect("Trainboard");
  while(WiFi.status() != WL_CONNECTED)
    yield();

  // Get RTC time
  configTime(GMT_OFFSET, DAYLIGHT_OFFSET, ntpServer);
  display.println("Getting time...");
  struct tm timeinfo;
  while(!getLocalTime(&timeinfo))
    yield();

  // JSON filter to only keep what we're going to use to save RAM, see https://arduinojson.org/v7/assistant and cff_filter.json
  filter["station"]["name"] = true;
  filter_stationboard_0 = filter["stationboard"].add<JsonObject>();
  filter_stationboard_0_stop = filter["stationboard"][0]["stop"].to<JsonObject>();
  filter_stationboard_0_stop["departure"] = true;
  filter_stationboard_0_stop["delay"] = true;
  filter_stationboard_0_stop["platform"] = true;
  filter_stationboard_0["category"] = true;
  filter_stationboard_0["number"] = true;
  filter_stationboard_0["to"] = true;

  // Trigger initial fetch
  dataRefresh = (REFRESH_INTERVAL_S-1) * 1000;
  display.println("Fetching data...");
  display.setBrightness(255);
}

void loop(void)
{
  if (dataRefresh > REFRESH_INTERVAL_S * 1000) {
    dataRefresh = 0;

    display.setFont(&helvR14_tf);
    display.setTextColor(TFT_WHITE, TFT_BLACK);
    
    HTTPClient http;
    // Craft URL with runtime params
    String URL = String(DATA_URL) + String("?id=") + String(stationList[selectedStation]) + String("&limit=") + String(line_count);
    Serial.println(URL);
    http.useHTTP10(true); // HTTP 1.0 for reliable json parsing, see https://arduinojson.org/v7/how-to/use-arduinojson-with-httpclient/#how-to-parse-a-json-document-from-an-http-response
    http.begin(URL);
    // Send request and check for errors
    int httpResponseCode = http.GET();
    if (httpResponseCode <= 0) {
      display.clear();
      display.setCursor(0, pos_station_y);
      display.println("HTTP Error:");
      display.println(httpResponseCode);
    }
    else {
      // Stream data into parser
      //Serial.printf("Original json length: %ld\n", http.getSize());
      WiFiClient stream = http.getStream();
      DeserializationError error = deserializeJson(doc, stream, DeserializationOption::Filter(filter));
      if(error) {
        display.clear();
        display.setCursor(0, pos_station_y);
        display.println("Failed to read json:");
        display.println(error.f_str());
      }
      else {
        //serializeJsonPretty(doc, Serial);
        // Only display if we actually got valid data
        if(!doc.isNull()) {
          //Serial.printf("Filtered json length: %d\n", measureJson(doc));
          drawTable();
        }
        else {
          display.clear();
          display.setCursor(pos_station_x, pos_station_y);
          display.println("No content");
        }
      }
    }
  }

  drawTime();

  // Station change button pressed
  if(btn.pressed()) {
    // Increment station list index and wrap around if needed
    if(++selectedStation >= stationListLen)
      selectedStation = 0;

    // Trigger refresh
    dataRefresh = (REFRESH_INTERVAL_S * 1000) - 200;

    // Save new value
    prefs.putInt("selectedStation", selectedStation);
  }
}

void drawTable()
{
  // Get number of data lines in case we got fewer than we have room for
  int numItems = doc["stationboard"].size();

  // Draw canvas
  display.clear();
  display.drawRect(0, 0, display.width(), frame_bottom, TFT_YELLOW);  // Outer frame
  display.drawRect(0, 0, display.width(), title_line_height, TFT_YELLOW); // Title bar
  display.drawLine(clock_separator_x, 0, clock_separator_x, title_line_height-1, TFT_YELLOW); // Title bar separator

  // Display station name
  display.setTextColor(TFT_WHITE, TFT_BLACK);
  display.setCursor(pos_station_x, pos_station_y);
  display.setFont(&helvR18_tf);
  const char* station = doc["station"]["name"];
  if(station == NULL) {
    display.print("No station!");
    return;
  }
  else {
    display.print(station);
  }
    
  // Display data lines
  display.setFont(&helvR14_tf);
  for(uint8_t i = 0; i < min(line_count, numItems); i++) {
    const uint32_t text_y = first_line_y+i*row_height-1;
    const uint32_t line_y = title_line_height+(i+1)*row_height;

    // Extract data
    String dest = doc["stationboard"][i]["to"];
    const char* depTime = doc["stationboard"][i]["stop"]["departure"];
    const char* platform = doc["stationboard"][i]["stop"]["platform"];
    const char* category = doc["stationboard"][i]["category"];
    const char* number = doc["stationboard"][i]["number"];
    const int delayed = doc["stationboard"][i]["stop"]["delay"];
    dest = String(dest).substring(0, max_dest_length); // Truncate destination if needed

    // Extract HH:MM from departure time string
    String deptimeFormatted(depTime);
    deptimeFormatted = deptimeFormatted.substring(11, 16);
    //Serial.printf("%s, %s, %s, %d\n", dest, depTime, platform, delayed);

    // Skip line if data is invalid
    if(dest == NULL || depTime == NULL|| platform == NULL) {
      display.setCursor(destination_column_x, text_y);
      display.print("Invalid line");
      continue;
    }

    // Display departure time with delay if any
    display.setCursor(time_column_x, text_y);
    display.print(deptimeFormatted);
    if(delayed > 0) {
      display.setTextColor(DELAYED_COLOR, TFT_BLACK);
      display.print("+");
      display.print(delayed);
      display.setTextColor(TFT_WHITE, TFT_BLACK);
    }
  
    // Display train ID if there is room for it
    if(display_trainid) {
      display.setCursor(trainid_column_x, text_y);
      display.print(String(category)+String(number));
    }
    
    // Display destination
    display.setCursor(destination_column_x, text_y);
    display.print(dest);

    // Display platform
    display.setCursor(platform_column_x, text_y);
    display.print(platform);

    // Draw horizontal separator
    display.drawLine(0, line_y, display.width()-1, line_y, TFT_YELLOW);
  }

  // Draw column separators
  display.drawLine(after_time_separator_x, title_line_height, after_time_separator_x, frame_bottom-1, TFT_YELLOW);
  display.drawLine(after_trainid_separator_x, title_line_height, after_trainid_separator_x, frame_bottom-1, TFT_YELLOW);
  display.drawLine(after_destination_separator_x, title_line_height, after_destination_separator_x, frame_bottom-1, TFT_YELLOW);
}

void drawTime()
{
  char timestr[] = "00:00:00";
  getTimeStr(timestr);
    
  display.setFont(&helvR18_tf);
  display.setTextColor(TFT_GREEN, TFT_BLACK);
  display.setCursor(pos_clock_x, pos_station_y);
  display.print(timestr);
}

// Pulls the time from the ESP32's onboard RTC
time_t getRTCTime()
{
  // create time holder variables
  time_t t;
  timeval tval;

  // get time from the RTC
  gettimeofday(&tval, NULL);

  // convert to time values we can actually use
  t = tval.tv_sec;          // seconds since epoch
  localtime(&t); // time struct

  // return seconds since epoch
  return t;
}

// Create time string in HH:MM:SS format from the ESP32's onboard RTC
void getTimeStr(char* timestr)
{
  time_t s = getRTCTime();
  struct tm * _tmi = localtime(&s);

  timestr[0] = '0' + (_tmi->tm_hour / 10);
  timestr[1] = '0' + (_tmi->tm_hour % 10);

  timestr[3] = '0' + (_tmi->tm_min / 10);
  timestr[4] = '0' + (_tmi->tm_min % 10);

  timestr[6] = '0' + (_tmi->tm_sec / 10);
  timestr[7] = '0' + (_tmi->tm_sec % 10);
}
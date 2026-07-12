#include <LovyanGFX.hpp>
#include <lgfx_user/LGFX_Sunton_ESP32-8048S070.h>
#include "crt_trainboard.h"
#include "fonts.h"
#include "WiFi.h"
#include <HTTPClient.h>
#include <ArduinoJSON.h>
#include <elapsedMillis.h>
#include <Button.h>
#include "credentials.h"

const int BUTTON_PIN = 0;

// Config
const char* ntpServer  = "europe.pool.ntp.org";

const uint32_t GMT_OFFSET = 3600;
const uint32_t DAYLIGHT_OFFSET = 3600;
const uint32_t REFRESH_INTERVAL_S = 60;
const uint16_t DELAYED_COLOR = 0xCA8A;

// Graphics placement
const int line_count = 17;
const int clock_separator_x = 800-100;
const int title_line_height = 40;
const int pos_title_y = 6;
const int pos_station_x = 10;
const int pos_clock_x = 800-95;
const int row_height = 25;
const int first_line_y = 42;
const int first_column_x = 5;
const int first_separator_x = first_column_x + 80;
const int second_column_x = first_separator_x + 4;
const int second_separator_x = first_separator_x + 100;
const int third_column_x = second_separator_x + 4;
const int third_separator_x = clock_separator_x;
const int fourth_column_x = third_separator_x + 4;
const int frame_bottom = first_line_y+(line_count*row_height);

// Fonts
static const lgfx::U8g2font helvR14_tf ( u8g2_font_helvR14_tf );
static const lgfx::U8g2font helvR18_tf ( u8g2_font_helvR18_tf );

// Station list
const int stationListLen = 5;
const char* stationList[stationListLen] = {"8504134", "8501120", "8507000", "8503000", "8505000"};

// Globals
LGFX display;
JsonDocument doc;
JsonDocument filter;
JsonObject filter_stationboard_0;
JsonObject filter_stationboard_0_stop;
elapsedMillis dataRefresh = 0;
Button btn(BUTTON_PIN);
int selectedStation = 0;

void setup(void)
{
  Serial.begin(115200);
  WiFi.begin(SSID, PASS);
  btn.begin();
  //display.setColorDepth(lgfx::color_depth_t::rgb565_2Byte); // RGB565 65536 colors
  //display.setColorDepth(lgfx::color_depth_t::grayscale_8bit); // Grayscale

  display.init();
  display.setFont(&helvR14_tf);
  display.println("Connecting...");

  while(WiFi.status() != WL_CONNECTED)
    yield();

  // Get RTC time
  configTime(GMT_OFFSET, DAYLIGHT_OFFSET, ntpServer);
  display.println("Getting time...");
  struct tm timeinfo;
  while(!getLocalTime(&timeinfo));

  // Get initial data set
  dataRefresh = (REFRESH_INTERVAL_S-1) * 1000;
  display.println("Fetching data...");

  // Filter, see https://arduinojson.org/v7/assistant and cff_filter.json
  filter["station"]["name"] = true;
  filter_stationboard_0 = filter["stationboard"].add<JsonObject>();
  filter_stationboard_0_stop = filter["stationboard"][0]["stop"].to<JsonObject>();
  filter_stationboard_0_stop["departure"] = true;
  filter_stationboard_0_stop["delay"] = true;
  filter_stationboard_0_stop["platform"] = true;
  filter_stationboard_0["category"] = true;
  filter_stationboard_0["number"] = true;
  filter_stationboard_0["operator"] = true;
  filter_stationboard_0["to"] = true;
}

void loop(void)
{
  if (dataRefresh > REFRESH_INTERVAL_S * 1000) {
    dataRefresh = 0;

    display.setFont(&helvR14_tf);
    display.setTextColor(TFT_WHITE, TFT_BLACK);
    
    HTTPClient http;
    String URL = String(DATA_URL) + String(stationList[selectedStation]) + String("&limit=") + String(line_count);
    Serial.println(URL);
    http.useHTTP10(true);
    http.setConnectTimeout(5000);
    http.setTimeout(5000);
    http.begin(URL);
    int httpResponseCode = http.GET();
    if (httpResponseCode <= 0) {
      display.clear();
      display.setCursor(pos_station_x, pos_title_y);
      display.println("HTTP Error:");
      display.println(httpResponseCode);
    }
    else {
      WiFiClient stream = http.getStream();
      DeserializationError error = deserializeJson(doc, stream, DeserializationOption::Filter(filter));
      if(error) {
        display.clear();
        display.setCursor(pos_station_x, pos_title_y);
        display.println("Failed to read json:");
        display.println(error.f_str());
      }
      else {
        serializeJsonPretty(doc, Serial);
        if(!doc.isNull()) {
          drawTable();
        }
        /*else {
          display.clear();
          display.setCursor(pos_station_x, pos_title_y);
          display.println("No content");
        }*/
      }
    }
  }
  drawTime();

  if(btn.pressed()) {
    if(++selectedStation >= stationListLen)
      selectedStation = 0;
    dataRefresh = (REFRESH_INTERVAL_S * 1000) - 200;
  }
}

void drawTable()
{
  // Get number of data lines
  int numItems = doc["stationboard"].size();

  display.clear();
  display.drawRect(0, 0, display.width(), frame_bottom, TFT_YELLOW);  // Outer frame
  display.drawRect(0, 0, display.width(), title_line_height, TFT_YELLOW); // Title bar
  display.drawLine(clock_separator_x, 0, clock_separator_x, title_line_height-1, TFT_YELLOW);   // Title bar separator

  // Line bars
  for(uint8_t i = 1; i < min(line_count, numItems); i++) {
    const uint32_t y = title_line_height+i*row_height;
    display.drawLine(0, y, display.width()-1, y, TFT_YELLOW);
  }

  // Station name
  display.setTextColor(TFT_WHITE, TFT_BLACK);
  display.setCursor(pos_station_x, pos_title_y);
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
    const uint32_t y = first_line_y+i*row_height;

    const char* dest = doc["stationboard"][i]["to"];
    const char* depTime = doc["stationboard"][i]["stop"]["departure"];
    const char* platform = doc["stationboard"][i]["stop"]["platform"];
    const char* category = doc["stationboard"][i]["category"];
    const char* number = doc["stationboard"][i]["number"];
    const char* op = doc["stationboard"][i]["operator"];
    int delayed = doc["stationboard"][i]["stop"]["delay"];
    String deptimeFormatted(depTime);
    deptimeFormatted = deptimeFormatted.substring(11, 16);
    //Serial.printf("%s, %s, %s, %d\n", dest, depTime, platform, delayed);

    // Skip line if data is invalid
    if(dest == NULL || depTime == NULL|| platform == NULL) {
      display.setCursor(second_column_x, y);
      display.print("Invalid line");
      continue;
    }

    display.setCursor(first_column_x, y);
    display.print(deptimeFormatted);
    if(delayed > 0) {
      display.setTextColor(DELAYED_COLOR, TFT_BLACK);
      display.print("+");
      display.print(delayed);
      display.setTextColor(TFT_WHITE, TFT_BLACK);
    }
    display.setCursor(second_column_x, y);
    display.print(String(category)+String(number));
    display.setCursor(third_column_x, y);
    display.print(dest);
    display.setCursor(fourth_column_x, y);
    display.print(platform);
  }

  // Column separators
  display.drawLine(first_separator_x, title_line_height, first_separator_x, frame_bottom-1, TFT_YELLOW);
  display.drawLine(second_separator_x, title_line_height, second_separator_x, frame_bottom-1, TFT_YELLOW);
  display.drawLine(third_separator_x, title_line_height, third_separator_x, frame_bottom-1, TFT_YELLOW);
}

void drawTime()
{
  char timestr[] = "00:00:00";
  getTimeStr(timestr);
    
  display.setFont(&helvR18_tf);
  display.setTextColor(TFT_GREEN, TFT_BLACK);
  display.setCursor(pos_clock_x, pos_title_y);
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
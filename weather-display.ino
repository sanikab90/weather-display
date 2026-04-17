#include <WiFi.h>
#include <HTTPClient.h>
#include <Arduino_JSON.h>
#include "EPD.h"
#include <NetworkClientSecure.h>
#include <WiFiClientSecure.h>
#include <moon_pic.h>
#include <time.h>

// Define the black and white image array as the buffer for the e-paper display

const char* ssid = "hehe";
const char* password = "x0302WOM";

// Define an array to store image data, with a size of 27200 bytes
uint8_t ImageBW[27200];

String lat = "47.65312096860146";   //latitude of location
String lon = "-122.35297734939587";  //longitude of location

// Default timer set to 10 seconds for testing
// For the final application, set an appropriate time interval based on the hourly/minute API call limits
unsigned long lastTime = 0;                // Last update time

// Define variables related to JSON data
String jsonBuffer;
int httpResponseCode;
JSONVar myObject;

// Define variables related to weather information
String weather;           //weather icon
String temperature;       //current temp
String humidity;          //current humidity
String rainPerc;     // short sentance of forecast
String wind_speed;        //speed of wind
String city_js = "Seattle, WA";//default set to seattle probably
String rain;              //probability of rain
String tempMin;               //temp min
String tempMax;               //temp max
String feelLike;
int weather_flag = 0;     // Weather icon flag

//display time
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = -28800;  // PST = UTC-8 (-8 * 3600)
const int   daylightOffset_sec = 3600; // 1 hour DST

// Function to display weather forecast
void UI_weather_forecast(){
  char buffer[100];  // Create a character array to store information

  // Clear the image and initialize the e-ink screen
  Paint_NewImage(ImageBW, EPD_W, EPD_H, 0, WHITE); //initalize paint buffer
  Paint_Clear(WHITE); // Clear the image content

  EPD_FastMode1Init(); // Initialize the e-ink screen
  EPD_Display_Clear(); // Clear the screen display
  EPD_Update(); // Update the screen
  EPD_Clear_R26A6H(); // Clear the e-ink screen cache
  
  // Draw partition lines DRAWS TO BUFFER
  EPD_DrawLine(0, 60, 792, 60, BLACK); // Draw a horizontal line
  EPD_DrawLine(270, 60, 270, 270, BLACK); // Draw a vertical line
  EPD_DrawLine(550, 60, 550, 270, BLACK);

  // Display the city name
  memset(buffer, 0, sizeof(buffer));
  snprintf(buffer, sizeof(buffer), "%s ", city_js);
  EPD_ShowString(10, 20, buffer, 24, BLACK);

  // Display update time
  memset(buffer, 0, sizeof(buffer));
  String updatetime = getFormattedTime();
  snprintf(buffer, sizeof(buffer), "%s", updatetime.c_str());
  EPD_ShowString(575, 20, buffer, 24, BLACK);

  // Display the wind speed
  memset(buffer, 0, sizeof(buffer));
  snprintf(buffer, sizeof(buffer), "Wind Speed: %s m/s", wind_speed); // Format the wind speed as a string
  EPD_ShowString(10, 70, buffer, 24, BLACK); // Display the wind speed

  // Display the humidity
  memset(buffer, 0, sizeof(buffer));
  snprintf(buffer, sizeof(buffer), "Humidity: %s", humidity); // Format the humidity as a string
  EPD_ShowString(10, 100, buffer, 24, BLACK); // Display the humidity
  
  // Display the temperature
  float x = atof(c_str(temperature));
  memset(buffer, 0, sizeof(buffer));
  snprintf(buffer, sizeof(buffer), "Current: %s F",  temperature); // Format the temperature as a string
  EPD_ShowString(300, 70, buffer, 24, BLACK); // Display the temperature

  //Display weather flag
  //TODO: need to fix pic.h to account for smaller icons
  // EPD_ShowPicture(4, 3, 432, 180, Weather_Num[weather_flag], WHITE);

  // EPD_ShowPicture(575, 40, 300, 300, first_quarter_bits, WHITE);

  //display max/min temperature
  memset(buffer, 0, sizeof(buffer));
  snprintf(buffer, sizeof(buffer), "H: %s F", tempMax);
  EPD_ShowString(300, 100, buffer, 24, BLACK);

  //display feels like
  memset(buffer, 0, sizeof(buffer));
  snprintf(buffer, sizeof(buffer), "L: %s F", tempMin);
  EPD_ShowString(300, 130, buffer, 24, BLACK);

  //Display feels like temp
  memset(buffer, 0, sizeof(buffer));
  snprintf(buffer, sizeof(buffer), "Feels Like: %s F", feelLike);
  EPD_ShowString(300, 160, buffer, 24, BLACK);

  // Update the e-ink screen display content
  EPD_Display(ImageBW); //THIS IS WHAT UPDATES THE EINK DISPLAY
  EPD_PartUpdate(); // Partially update the screen
  EPD_DeepSleep(); // Enter deep sleep mode
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  // Connect to the WiFi network
  WiFi.begin(ssid, password);
  Serial.println("Connecting");
  
  //attempt to connect to the wifi 20 times and throw an error if failed to avoid infinate loop
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("\nFailed to connect to WiFi!");
    return;
  }
  Serial.println("");
  Serial.print("Connected to WiFi network with IP Address: ");
  Serial.println(WiFi.localIP()); // Print the IP address after successful connection

  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  Serial.println("Waiting for ntp time sync");
  struct tm timeinfo;

  if(!getLocalTime(&timeinfo)){
    Serial.println("Failed to get time");
  } else {
    Serial.println("Time Synced");
  }

  // Set the screen power pin to output mode and set it to high level to turn on the power
  pinMode(7, OUTPUT);  // Set GPIO 7 to output mode
  digitalWrite(7, HIGH);  // Set GPIO 7 to high level to turn on the power

  // Initialize the e-paper display
  EPD_GPIOInit();  // Initialize the GPIO pins of the e-paper
}

void loop() {
  unsigned long currentTime = millis();

  if(currentTime - lastTime >= 3600000UL || lastTime == 0){
    lastTime = currentTime;
    js_analysis();   // Parse weather data
    UI_weather_forecast(); // Update weather display
  }
}

String getFormattedTime() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    return "Time unavailable";
  }
  char timeStr[30];
  strftime(timeStr, sizeof(timeStr), "Updated: %I:%M %p", &timeinfo);
  return String(timeStr);
}

void js_analysis()
{
  // Check if successfully connected to the WiFi network
  if (WiFi.status() == WL_CONNECTED) {
    // Build the API request URL
    String serverPath = "https://api.openweathermap.org/data/2.5/weather?q=Seattle,us&units=imperial&APPID=cbb5b633d08d9d95dbf97961c44881ad";

    //single attempt wifi connect + check
    jsonBuffer = httpGETRequest(serverPath.c_str());
    if (httpResponseCode != 200) {
      Serial.print("Bad HTTP response: ");
      Serial.println(httpResponseCode);
      return;
    }

    myObject = JSON.parse(jsonBuffer);
    if (JSON.typeof(myObject) == "undefined"){
      Serial.println("Parsing input failed"); 
      return;
    }

    // Extract weather information from the parsed JSON data
    weather      = JSON.stringify(myObject["weather"][0]["main"]);
    temperature  = JSON.stringify(myObject["main"]["temp"]);
    humidity     = JSON.stringify(myObject["main"]["humidity"]);
    rainPerc = JSON.stringify(myObject["rain"]["1h"]);
    wind_speed   = JSON.stringify(myObject["wind"]["speed"]);
    tempMin          = JSON.stringify(myObject["main"]["temp_min"]);
    tempMax          = JSON.stringify(myObject["main"]["temp_max"]);
    feelLike      = JSON.stringify(myObject["main"]["feels_like"]);

    // Print the extracted weather information
    // Serial.println(myObject);
    // Serial.println(weather);
    // Serial.print(feelLike);
    // Serial.println(temperature);
    // Serial.print("String humidity: ");
    // Serial.println(humidity);
    // Serial.print("String rainPerc: ");
    // Serial.println(rainPerc);
    // Serial.print("String wind_speed: ");
    // Serial.println(wind_speed);

    // Set the weather icon flag based on the weather description
    if (weather.indexOf("clouds") != -1 || weather.indexOf("Clouds") != -1) {
      weather_flag = 1; // Cloudy
    } else if (weather.indexOf("clear sky") != -1 || weather.indexOf("Clear sky") != -1) {
      weather_flag = 3; // Clear sky
    } else if (weather.indexOf("rain") != -1 || weather.indexOf("Rain") != -1) {
      weather_flag = 5; // Rainy
    } else if (weather.indexOf("thunderstorm") != -1 || weather.indexOf("Thunderstorm") != -1) {
      weather_flag = 2; // Thunderstorm
    } else if (weather.indexOf("snow") != -1 || weather.indexOf("Snow") != -1) {
      weather_flag = 4; // Snowy
    } else if (weather.indexOf("mist") != -1 || weather.indexOf("Mist") != -1) {
      weather_flag = 0; // Foggy
    }
  }
  else {
    // Print a message if the WiFi connection is lost
    Serial.println("WiFi Disconnected");
  }
}

// Define the HTTP GET request function
String httpGETRequest(const char* serverName) {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;

  // Initialize the HTTP client and specify the requested server URL
  http.begin(client, serverName);
  // http.addHeader("User-Agent", "ESP32WeatherDisplay/1.0 (sanikab90@gmail.com)");
  // http.addHeader("Accept", "application/geo+json");

  // Send an HTTP GET request
  httpResponseCode = http.GET();

  // Initialize the returned response content
  String payload = "{}";

  // Check the response code and process the response content
  if (httpResponseCode > 0) {
    payload = http.getString(); // Get the response content
  }
  else {
    Serial.print("Error code: ");
    Serial.println(httpResponseCode); // Print the error code
  }
  // Release the HTTP client resources
  client.stop();
  http.end();

  return payload; // Return the response content
}
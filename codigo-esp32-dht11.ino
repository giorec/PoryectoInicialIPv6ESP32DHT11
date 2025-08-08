#include <WiFi.h>
#include <WebServer.h>
#include "DHT.h"

#define DHTPIN 4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

const char* ssid = "Tricoder";
const char* password = "12345578";

WebServer server(80);

struct Measurement {
  String date;
  float temperature;
  float humidity;
};

Measurement measurements[10];
int measurementIndex = 0;
unsigned long lastMeasurementTime = 0;
const unsigned long measurementInterval = 5000;

void setup() {
  Serial.begin(115200);
  dht.begin();

  WiFi.begin(ssid, password);
  Serial.println("Conectando a WiFi...");
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Intentando conectar...");
  }

  Serial.println("Conectado a WiFi");
  Serial.print("IP IPv4: ");
  Serial.println(WiFi.localIP());

  WiFi.enableIPv6();
  Serial.println("Soporte para IPv6 activado (si es soportado por la red).");

  server.on("/dht", []() {
    float temp = dht.readTemperature();
    float hum = dht.readHumidity();
    String alertMessage = "";

    if (isnan(temp) || isnan(hum)) {
      server.send(500, "text/plain", "Error leyendo el sensor DHT11");
      return;
    }

    if (temp > 30) alertMessage += "<p class='alert red'>¡Temperatura alta!</p>";
    else if (temp < 15) alertMessage += "<p class='alert blue'>Temperatura baja</p>";
    if (hum > 70) alertMessage += "<p class='alert red'>¡Humedad alta!</p>";
    else if (hum < 30) alertMessage += "<p class='alert blue'>Humedad baja</p>";

    String html = R"rawliteral(
      <!DOCTYPE html><html lang='es'>
      <head>
        <meta charset='UTF-8'>
        <meta name='viewport' content='width=device-width, initial-scale=1.0'>
        <meta http-equiv='refresh' content='5'>
        <title>Monitoreo Ambiental</title>
        <style>
          body { font-family: Arial; background: #e0f7fa; margin: 0; padding: 0; display: flex; justify-content: center; }
          .card { background: white; margin-top: 50px; padding: 20px; border-radius: 10px; box-shadow: 0 4px 10px rgba(0,0,0,0.1); width: 90%; max-width: 400px; text-align: center; }
          h1 { color: #00796b; }
          p { font-size: 1.2em; margin: 10px 0; }
          .alert { font-weight: bold; }
          .red { color: red; }
          .blue { color: blue; }
          button { padding: 10px 15px; background: #00796b; color: white; border: none; border-radius: 5px; margin-top: 10px; cursor: pointer; }
          button:hover { background: #004d40; }
        </style>
      </head>
      <body>
        <div class='card'>
          <h1>Monitoreo Ambiental</h1>
          %ALERTS%
          <p>🌡️ Temperatura: <strong>%TEMP%</strong> °C</p>
          <p>💧 Humedad: <strong>%HUM%</strong> %</p>
          <button onclick="location.href='/download'">📄 Descargar Reporte</button>
        </div>
      </body></html>
    )rawliteral";

    html.replace("%ALERTS%", alertMessage);
    html.replace("%TEMP%", String(temp));
    html.replace("%HUM%", String(hum));

    server.send(200, "text/html", html);
  });

  server.on("/", []() {
    server.send(200, "text/html", "<h2>Servidor Web ESP32</h2><a href='/dht'>Ver Sensores</a>");
  });

  server.on("/download", HTTP_GET, []() {
    String report = "Fecha,Temperatura,Humedad\n";
    for (int i = 0; i < measurementIndex; i++) {
      report += "\"" + measurements[i].date + "\"," + String(measurements[i].temperature) + "," + String(measurements[i].humidity) + "\n";
    }
    server.sendHeader("Content-Disposition", "attachment; filename=\"reporte.csv\"");
    server.send(200, "text/csv", report);
  });
  server.begin();
}

void loop() {
  server.handleClient();
  if (millis() - lastMeasurementTime >= measurementInterval) {
    lastMeasurementTime = millis();
    float temp = dht.readTemperature();
    float hum = dht.readHumidity();
    if (!isnan(temp) && !isnan(hum)) {
      if (measurementIndex < 10) {
        measurements[measurementIndex++] = {getCurrentDate(), temp, hum};
      } else {
        for (int i = 1; i < 10; i++) measurements[i - 1] = measurements[i];
        measurements[9] = {getCurrentDate(), temp, hum};
      }
    }
  }
}

String getCurrentDate() {
  time_t now;
  struct tm timeinfo;
  time(&now);
  localtime_r(&now, &timeinfo);
  char buffer[11];
  strftime(buffer, sizeof(buffer), "%Y-%m-%d", &timeinfo);
  return String(buffer);
}
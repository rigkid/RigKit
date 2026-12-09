#include "Hal.h"

#include "rig_esp_features.h"

#if defined(ARDUINO)

#include <Arduino.h>
#include <Preferences.h>

#include <cstdio>
#include <cstring>

#if defined(RIGKIT_ESP_WIFI)
#include <ESPmDNS.h>
#include <WiFi.h>
#include <esp_wifi.h>
#endif

#if defined(RIGKIT_ESP_STATUS_LED)
#include <FastLED.h>
#endif

namespace rigkit::espapp {
namespace {

SemaphoreHandle_t gLock = nullptr;
char gLine[64];
size_t gLineLen = 0;

#if defined(RIGKIT_ESP_STATUS_LED)
CRGB gLeds[RIGKIT_ESP_STATUS_LED_COUNT];
bool gLedsReady = false;
bool gLedShown = false;
uint8_t gLastR = 0;
uint8_t gLastG = 0;
uint8_t gLastB = 0;

uint8_t scale(float v, float a) {
	float s = v * a;
	if (s < 0.f) {
		s = 0.f;
	}
	if (s > 1.f) {
		s = 1.f;
	}
	return static_cast<uint8_t>(s * 255.f + 0.5f);
}
#endif

} // namespace

void halLockInit() {
	if (!gLock) {
		gLock = xSemaphoreCreateMutex();
	}
}

void halLock() {
	if (gLock) {
		xSemaphoreTake(gLock, portMAX_DELAY);
	}
}

void halUnlock() {
	if (gLock) {
		xSemaphoreGive(gLock);
	}
}

void halPrint(const char* text) {
	if (text) {
		Serial.print(text);
	}
}

bool halReadLine(char* buf, size_t cap) {
	if (!buf || cap == 0) {
		return false;
	}
	while (Serial.available() > 0) {
		const char c = static_cast<char>(Serial.read());
		if (c == '\r') {
			continue;
		}
		if (c == '\n') {
			gLine[gLineLen] = '\0';
			gLineLen = 0;
			std::snprintf(buf, cap, "%s", gLine);
			return buf[0] != '\0';
		}
		if (gLineLen + 1 < sizeof gLine) {
			gLine[gLineLen++] = c;
		}
	}
	return false;
}

#if defined(RIGKIT_ESP_WIFI)
constexpr uint32_t kStaJoinTimeoutMs = 20000;
constexpr uint32_t kStaRetryFromApMs = 60000;
bool gStaFallback = false;
bool gStaJoining = false;
bool gMdnsUp = false;
uint32_t gStaJoinStartMs = 0;
uint32_t gLastRetryMs = 0;

void startMdns(const Radio& radio) {
	const char* raw = radio.hostname[0] ? radio.hostname : (radio.apSsid[0] ? radio.apSsid : "rigkit");
	char host[64];
	size_t n = 0;
	for (size_t i = 0; raw[i] && n + 1 < sizeof host; ++i) {
		char c = raw[i];
		if (c >= 'A' && c <= 'Z') {
			c = static_cast<char>(c - 'A' + 'a');
		}
		if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-') {
			host[n++] = c;
		} else if (n > 0 && host[n - 1] != '-') {
			host[n++] = '-';
		}
	}
	while (n > 0 && host[n - 1] == '-') {
		--n;
	}
	host[n] = '\0';
	if (n == 0) {
		std::snprintf(host, sizeof host, "%s", "rigkit");
	}
	MDNS.end();
	if (MDNS.begin(host)) {
		MDNS.addService("http", "tcp", 80);
		MDNS.setInstanceName(host);
		gMdnsUp = true;
	} else {
		gMdnsUp = false;
	}
}

void beginSoftAp(const Radio& radio, int channel) {
	const char* ap = radio.apSsid[0] ? radio.apSsid : "RigKit";
	const char* pass = std::strlen(radio.apPass) >= 8 ? radio.apPass : nullptr;
	if (!WiFi.softAP(ap, pass, channel) && pass != nullptr) {
		WiFi.softAP(ap, nullptr, channel);
	}
}

void beginSta(const Radio& radio) {
	if (!radio.staSsid[0]) {
		return;
	}
	if (radio.staPass[0]) {
		WiFi.begin(radio.staSsid, radio.staPass);
	} else {
		WiFi.begin(radio.staSsid);
	}
}
#endif

void halRadioApply(const Radio& radio) {
#if defined(RIGKIT_ESP_WIFI)
	int channel = radio.channel;
	if (channel < 1 || channel > 14) {
		channel = 1;
	}
	gStaFallback = false;
	gStaJoining = false;
	gMdnsUp = false;
	MDNS.end();
	WiFi.persistent(false);
	WiFi.disconnect(true, true);
	WiFi.softAPdisconnect(true);
	WiFi.mode(WIFI_OFF);
	delay(80);
	if (radio.mode == RadioMode::Off) {
		return;
	}
	if (radio.mode == RadioMode::Ap) {
		WiFi.mode(WIFI_AP);
		delay(50);
		WiFi.setSleep(false);
		beginSoftAp(radio, channel);
		delay(100);
		startMdns(radio);
		return;
	}
	if (radio.mode == RadioMode::Sta) {
		if (!radio.staSsid[0]) {
			WiFi.mode(WIFI_AP);
			delay(50);
			WiFi.setSleep(false);
			beginSoftAp(radio, channel);
			gStaFallback = true;
			gLastRetryMs = millis();
			delay(100);
			startMdns(radio);
			return;
		}
		WiFi.mode(WIFI_STA);
		delay(50);
		WiFi.setSleep(false);
		WiFi.setAutoReconnect(true);
		beginSta(radio);
		gStaJoining = true;
		gStaJoinStartMs = millis();
		return;
	}
	// RadioMode::ApSta
	WiFi.mode(WIFI_AP_STA);
	delay(50);
	WiFi.setSleep(false);
	WiFi.setAutoReconnect(true);
	beginSoftAp(radio, channel);
	beginSta(radio);
	delay(100);
	startMdns(radio);
#else
	(void)radio;
#endif
}

void halRadioTick(const Radio& radio) {
#if defined(RIGKIT_ESP_WIFI)
	if (radio.mode != RadioMode::Sta) {
		return;
	}
	const uint32_t now = millis();
	if (gStaJoining) {
		if (WiFi.status() == WL_CONNECTED) {
			gStaJoining = false;
			gStaFallback = false;
			if (!gMdnsUp) {
				startMdns(radio);
			}
			return;
		}
		if (now - gStaJoinStartMs >= kStaJoinTimeoutMs) {
			int channel = radio.channel;
			if (channel < 1 || channel > 14) {
				channel = 1;
			}
			gStaJoining = false;
			gStaFallback = true;
			gLastRetryMs = now;
			WiFi.disconnect(true, true);
			WiFi.mode(WIFI_AP);
			delay(50);
			WiFi.setSleep(false);
			beginSoftAp(radio, channel);
			startMdns(radio);
			halPrint("radio sta timeout — AP fallback\n");
		}
		return;
	}
	if (gStaFallback && radio.staSsid[0] && now - gLastRetryMs >= kStaRetryFromApMs) {
		gLastRetryMs = now;
		if (WiFi.softAPgetStationNum() == 0) {
			gStaFallback = false;
			gStaJoining = true;
			gStaJoinStartMs = now;
			gMdnsUp = false;
			MDNS.end();
			WiFi.softAPdisconnect(true);
			WiFi.mode(WIFI_STA);
			delay(50);
			WiFi.setSleep(false);
			WiFi.setAutoReconnect(true);
			beginSta(radio);
		}
	}
#else
	(void)radio;
#endif
}

void halRadioRead(RadioCache& cache) {
	cache = {};
#if defined(RIGKIT_ESP_WIFI)
	wifi_mode_t mode = WIFI_MODE_NULL;
	if (esp_wifi_get_mode(&mode) != ESP_OK || mode == WIFI_MODE_NULL) {
		return;
	}
	cache.staFallback = gStaFallback;
	IPAddress ip;
	if (mode == WIFI_MODE_STA || (mode == WIFI_MODE_APSTA && WiFi.status() == WL_CONNECTED)) {
		cache.connected = WiFi.status() == WL_CONNECTED;
		ip = WiFi.localIP();
		cache.rssi = WiFi.RSSI();
	} else {
		cache.connected = true;
		ip = WiFi.softAPIP();
	}
	const String text = ip.toString();
	std::snprintf(cache.ip, sizeof cache.ip, "%s", text.c_str());
#endif
}

void halLedShow(float r, float g, float b, float a) {
#if defined(RIGKIT_ESP_STATUS_LED)
	if (!gLedsReady) {
		FastLED.addLeds<WS2812B, RIGKIT_ESP_STATUS_LED_PIN, GRB>(gLeds,
																 RIGKIT_ESP_STATUS_LED_COUNT);
		gLedsReady = true;
	}
	const uint8_t rr = scale(r, a);
	const uint8_t gg = scale(g, a);
	const uint8_t bb = scale(b, a);
	if (gLedShown && rr == gLastR && gg == gLastG && bb == gLastB) {
		return;
	}
	gLedShown = true;
	gLastR = rr;
	gLastG = gg;
	gLastB = bb;
	for (int i = 0; i < RIGKIT_ESP_STATUS_LED_COUNT; ++i) {
		gLeds[i] = CRGB(rr, gg, bb);
	}
	FastLED.show();
#else
	(void)r;
	(void)g;
	(void)b;
	(void)a;
#endif
}

bool halLoadBlob(const char* key, std::string& out) {
	if (!key) {
		return false;
	}
	Preferences prefs;
	if (!prefs.begin("rigkit", true)) {
		return false;
	}
	String value = prefs.getString(key, "");
	prefs.end();
	if (value.length() == 0) {
		return false;
	}
	out.assign(value.c_str(), value.length());
	return true;
}

void halSaveBlob(const char* key, const std::string& value) {
	if (!key) {
		return;
	}
	Preferences prefs;
	if (!prefs.begin("rigkit", false)) {
		return;
	}
	prefs.putString(key, value.c_str());
	prefs.end();
}

const HalView* halView() {
	return nullptr;
}

void halStubPushLine(const char* line) {
	(void)line;
}

} // namespace rigkit::espapp

#endif

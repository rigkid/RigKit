#include "App.h"

#include "Hal.h"
#include "Json.h"
#include "Telnet.h"
#include "rig_esp_features.h"

#if defined(ARDUINO) && defined(RIGKIT_ESP_WIFI)

#include "web_ui_gz.inc"

#include <ESPAsyncWebServer.h>

#if defined(BOARD_HAS_PSRAM)
#include <esp_heap_caps.h>
#endif

#include <cstdlib>
#include <cstring>

namespace rigkit::espapp {
namespace {

AsyncWebServer gServer(80);
AsyncWebSocket gWs("/ws");
App* gApp = nullptr;
bool gStarted = false;
constexpr size_t kBodyMax = RIGKIT_ESP_BODY_MAX;
constexpr uint32_t kBodyStaleMs = 15000;
char* gBody = nullptr;
size_t gBodyLen = 0;
bool gBodyOk = false;
bool gBodyBusy = false;
AsyncWebServerRequest* gBodyOwner = nullptr;
uint32_t gBodyLastMs = 0;
std::string gLastCache;
uint32_t gLastPushMs = 0;

bool ensureBodyBuf() {
	if (gBody) {
		return true;
	}
#if defined(BOARD_HAS_PSRAM)
	gBody = static_cast<char*>(heap_caps_malloc(kBodyMax, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#endif
	if (!gBody) {
		gBody = static_cast<char*>(std::malloc(kBodyMax));
	}
	if (gBody) {
		gBody[0] = '\0';
	}
	return gBody != nullptr;
}

void invalidateBody() {
	gBodyOk = false;
	gBodyLen = 0;
	if (gBody) {
		gBody[0] = '\0';
	}
}

void clearBodyOwner() {
	gBodyBusy = false;
	gBodyOwner = nullptr;
	gBodyLastMs = 0;
	invalidateBody();
}

void sendJson(AsyncWebServerRequest* request, const std::string& body, int code) {
	AsyncWebServerResponse* response =
		request->beginResponse(code, "application/json", String(body.c_str()));
	response->addHeader("Cache-Control", "no-store");
	request->send(response);
}

void sendError(AsyncWebServerRequest* request, const std::string& message, int code = 400) {
	json::Value root = json::Value::obj();
	root.set("error", json::Value::str(message));
	sendJson(request, root.dump(), code);
}

void collectBody(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index,
				 size_t total) {
	const uint32_t now = millis();
	if (index == 0) {
		if (gBodyBusy && gBodyOwner != request) {
			if (gBodyLastMs != 0 && now - gBodyLastMs > kBodyStaleMs) {
				clearBodyOwner();
			} else {
				return;
			}
		}
		gBodyBusy = true;
		gBodyOwner = request;
		gBodyLastMs = now ? now : 1;
		invalidateBody();
		AsyncWebServerRequest* owner = request;
		request->onDisconnect([owner]() {
			if (gBodyOwner == owner && gBodyBusy) {
				clearBodyOwner();
			}
		});
		if (!ensureBodyBuf() || total >= kBodyMax) {
			return;
		}
		gBodyOk = true;
	} else if (gBodyOwner != request) {
		return;
	}
	gBodyLastMs = now ? now : 1;
	if (!gBodyOk || !gBody) {
		return;
	}
	if (total >= kBodyMax || index + len >= kBodyMax) {
		invalidateBody();
		return;
	}
	std::memcpy(gBody + index, data, len);
	gBodyLen = index + len;
	gBody[gBodyLen] = '\0';
}

bool takeBody(AsyncWebServerRequest* request, std::string& out) {
	if (!gApp) {
		sendError(request, "app not ready", 503);
		return false;
	}
	if (gBodyOwner != nullptr && gBodyOwner != request) {
		sendError(request, "body too large or busy", 503);
		return false;
	}
	if (!gBodyOk || !gBody) {
		clearBodyOwner();
		sendError(request, "body too large");
		return false;
	}
	out.assign(gBody, gBodyLen);
	clearBodyOwner();
	return true;
}

void handleStateGet(AsyncWebServerRequest* request) {
	halLock();
	const std::string body = gApp ? stateJson(*gApp) : "{}";
	halUnlock();
	sendJson(request, body, 200);
}

void handleCacheGet(AsyncWebServerRequest* request) {
	halLock();
	const std::string body = gApp ? cacheJson(*gApp) : "{}";
	halUnlock();
	sendJson(request, body, 200);
}

void handlePrefsGet(AsyncWebServerRequest* request) {
	halLock();
	const std::string body = gApp ? prefsJson(*gApp) : "{}";
	halUnlock();
	sendJson(request, body, 200);
}

void handleStatePatch(AsyncWebServerRequest* request) {
	std::string raw;
	if (!takeBody(request, raw)) {
		return;
	}
	std::string err;
	halLock();
	const bool ok = patchState(*gApp, raw, err);
	const std::string body = ok ? stateJson(*gApp) : "";
	halUnlock();
	if (!ok) {
		sendError(request, err.empty() ? "bad document" : err);
		return;
	}
	sendJson(request, body, 200);
}

void handlePrefsPatch(AsyncWebServerRequest* request) {
	std::string raw;
	if (!takeBody(request, raw)) {
		return;
	}
	std::string err;
	halLock();
	const bool ok = patchPrefs(*gApp, raw, err);
	halUnlock();
	if (!ok) {
		sendError(request, err.empty() ? "bad preferences" : err);
		return;
	}
	sendJson(request, "{\"ok\":true}", 200);
}

void handlePass(AsyncWebServerRequest* request) {
	std::string raw;
	if (!takeBody(request, raw)) {
		return;
	}
	std::string err;
	halLock();
	const bool ok = postPass(*gApp, raw, err);
	halUnlock();
	if (!ok) {
		sendError(request, err.empty() ? "bad password" : err);
		return;
	}
	sendJson(request, "{\"ok\":true}", 200);
}

void handleApPass(AsyncWebServerRequest* request) {
	std::string raw;
	if (!takeBody(request, raw)) {
		return;
	}
	std::string err;
	halLock();
	const bool ok = postApPass(*gApp, raw, err);
	halUnlock();
	if (!ok) {
		sendError(request, err.empty() ? "bad ap password" : err);
		return;
	}
	sendJson(request, "{\"ok\":true}", 200);
}

void handleAction(AsyncWebServerRequest* request) {
	std::string raw;
	if (!takeBody(request, raw)) {
		return;
	}
	std::string err;
	halLock();
	const bool ok = postAction(*gApp, raw, err);
	const std::string body = ok ? cacheJson(*gApp) : "";
	halUnlock();
	if (!ok) {
		sendError(request, err.empty() ? "bad action" : err);
		return;
	}
	sendJson(request, body, 200);
}

void onBody(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
	collectBody(request, data, len, index, total);
}

void pushCacheIfChanged(bool force) {
	if (!gApp || gWs.count() == 0) {
		return;
	}
	halLock();
	const std::string body = cacheJson(*gApp);
	halUnlock();
	if (!force && body == gLastCache) {
		return;
	}
	gLastCache = body;
	std::string msg = "{\"type\":\"cache\",\"cache\":";
	msg += body;
	msg += "}";
	gWs.textAll(msg.c_str());
}

void onWsEvent(AsyncWebSocket* server, AsyncWebSocketClient* client, AwsEventType type, void* arg,
			   uint8_t* data, size_t len) {
	(void)server;
	if (type == WS_EVT_CONNECT) {
		pushCacheIfChanged(true);
		return;
	}
	if (type != WS_EVT_DATA || !gApp || !client) {
		return;
	}
	AwsFrameInfo* info = static_cast<AwsFrameInfo*>(arg);
	// Reject fragmented or non-text frames cleanly instead of parsing partial JSON.
	if (!info || info->opcode != WS_TEXT || !info->final || info->index != 0 || info->len != len) {
		return;
	}
	std::string body(reinterpret_cast<const char*>(data), len);
	json::Value root;
	std::string err;
	if (!json::parse(body.c_str(), root, err) || root.type != json::Value::Type::Object) {
		client->text("{\"error\":\"bad json\"}");
		return;
	}
	const json::Value* typeVal = root.find("type");
	const std::string typeStr =
		(typeVal && typeVal->type == json::Value::Type::String) ? typeVal->s : "";
	if (typeStr == "action") {
		const json::Value* id = root.find("actionId");
		json::Value payload = json::Value::obj();
		if (id && id->type == json::Value::Type::String) {
			payload.set("actionId", json::Value::str(id->s));
		}
		halLock();
		const bool ok = postAction(*gApp, payload.dump(), err);
		const std::string cache = ok ? cacheJson(*gApp) : "";
		halUnlock();
		if (!ok) {
			client->text("{\"error\":\"bad action\"}");
			return;
		}
		std::string msg = "{\"type\":\"cache\",\"cache\":";
		msg += cache;
		msg += "}";
		client->text(msg.c_str());
		return;
	}
	if (typeStr == "patchState") {
		const json::Value* doc = root.find("document");
		std::string payload = doc ? doc->dump() : body;
		halLock();
		const bool ok = patchState(*gApp, payload, err);
		const std::string state = ok ? stateJson(*gApp) : "";
		halUnlock();
		if (!ok) {
			client->text("{\"error\":\"bad document\"}");
			return;
		}
		std::string msg = "{\"type\":\"state\",\"state\":";
		msg += state;
		msg += "}";
		client->text(msg.c_str());
		return;
	}
	if (typeStr == "patchPrefs") {
		halLock();
		const bool ok = patchPrefs(*gApp, body, err);
		halUnlock();
		client->text(ok ? "{\"ok\":true}" : "{\"error\":\"bad preferences\"}");
		return;
	}
}

} // namespace

void webStart(App& app) {
	gApp = &app;
	if (gStarted) {
		return;
	}
	gStarted = true;
	ensureBodyBuf();
	gWs.onEvent(onWsEvent);
	gServer.addHandler(&gWs);
	// ESPAsyncWebServer v3 defaults plain string URIs to BackwardCompatible prefix
	// matching; use exact matchers so parent routes never swallow sub-routes.
	gServer.on(AsyncURIMatcher::exact("/"), HTTP_GET, [](AsyncWebServerRequest* request) {
		AsyncWebServerResponse* response =
			request->beginResponse(200, "text/html", kWebUiGz, kWebUiGzLen);
		response->addHeader("Content-Encoding", "gzip");
		response->addHeader("Cache-Control", "no-store");
		request->send(response);
	});
	gServer.on(AsyncURIMatcher::exact("/api/state"), HTTP_GET, handleStateGet);
	gServer.on(AsyncURIMatcher::exact("/api/cache"), HTTP_GET, handleCacheGet);
	gServer.on(AsyncURIMatcher::exact("/api/preferences"), HTTP_GET, handlePrefsGet);
	gServer.on(AsyncURIMatcher::exact("/api/state"), HTTP_PATCH, handleStatePatch, nullptr, onBody);
	gServer.on(AsyncURIMatcher::exact("/api/preferences"), HTTP_PATCH, handlePrefsPatch, nullptr,
			   onBody);
	gServer.on(AsyncURIMatcher::exact("/api/sta-pass"), HTTP_POST, handlePass, nullptr, onBody);
	gServer.on(AsyncURIMatcher::exact("/api/ap-pass"), HTTP_POST, handleApPass, nullptr, onBody);
	gServer.on(AsyncURIMatcher::exact("/api/action"), HTTP_POST, handleAction, nullptr, onBody);
	gServer.begin();
	telnetStart();
}

void webPoll(App& app) {
	(void)app;
	gWs.cleanupClients();
	const uint32_t now = millis();
	if (now - gLastPushMs >= 500) {
		gLastPushMs = now;
		pushCacheIfChanged(false);
	}
}

} // namespace rigkit::espapp

#else

namespace rigkit::espapp {

void webStart(App& app) {
	(void)app;
}

void webPoll(App& app) {
	(void)app;
}

} // namespace rigkit::espapp

#endif

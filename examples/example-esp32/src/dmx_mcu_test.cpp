#include "DmxBuffer.h"
#include "Sacn.h"
#include "SacnCodec.h"

#include <cstdio>
#include <cstring>

namespace {

int gFails = 0;

void check(bool ok, const char* text, int line) {
	if (ok) {
		return;
	}
	std::fprintf(stderr, "fail:%d %s\n", line, text);
	++gFails;
}

} // namespace

#define CHECK(cond) check((cond), #cond, __LINE__)

int main() {
	using namespace rigkit;
	using namespace rigkit::sacn;

	// 1. Host-free DmxBuffer under RIGKIT_MCU (fixed capacity, zero heap allocs).
	DmxBuffer buf;
	CHECK(!buf.setChannel(0, 128, 1));
	CHECK(!buf.setChannel(513, 128, 1));
	CHECK(buf.setChannel(1, 200, 1));
	CHECK(buf.setChannel(512, 77, 1));
	CHECK(buf.channel(1, 1) == 200);
	CHECK(buf.channel(512, 1) == 77);
	CHECK(buf.channel(2, 1) == 0);
	CHECK(buf.universeCount() == 1);

	const uint8_t run[4] = {10, 20, 30, 40};
	CHECK(buf.setChannels(run, 4, 10, 2));
	CHECK(buf.channel(10, 2) == 10);
	CHECK(buf.channel(13, 2) == 40);
	CHECK(buf.universeCount() == 2);

	// Bounded slot table on RIGKIT_MCU (RIGKIT_DMX_MAX_UNIVERSES = 4 by default).
	CHECK(buf.setChannel(1, 1, 3));
	CHECK(buf.setChannel(1, 2, 4));
	CHECK(!buf.setChannel(1, 3, 5));
	CHECK(buf.universeCount() == RIGKIT_DMX_MAX_UNIVERSES);

	// 2. Stateless SacnCodec encode / decode round-trip + bad packet rejection.
	char mcast[16]{};
	multicastAddress(1, mcast);
	CHECK(std::strcmp(mcast, "239.255.0.1") == 0);
	multicastAddress(0x0102, mcast);
	CHECK(std::strcmp(mcast, "239.255.1.2") == 0);

	uint8_t pkt[kSacnPacketSize]{};
	const uint8_t cid[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
	initPacketTemplate(pkt, cid, "ESP32 Test", 150);
	uint8_t srcLevels[512]{};
	srcLevels[0] = 0xAA;
	srcLevels[255] = 0x55;
	srcLevels[511] = 0xCC;
	writePacketPayload(pkt, 7, 42, srcLevels);

	SacnFrame frame{};
	CHECK(decodePacket(pkt, sizeof(pkt), frame));
	CHECK(frame.universe == 7);
	CHECK(frame.priority == 150);
	CHECK(frame.sequence == 42);
	CHECK(frame.startCode == 0);
	CHECK(frame.channelCount == 512);
	CHECK(frame.levels[0] == 0xAA);
	CHECK(frame.levels[255] == 0x55);
	CHECK(frame.levels[511] == 0xCC);

	pkt[4] = 'X';
	CHECK(!decodePacket(pkt, sizeof(pkt), frame));

	// 3. End-to-end UDP loopback TX -> RX via rigNet UdpSocket + cadence gating.
	Sacn rx;
	CHECK(rx.listen(0));
	CHECK(rx.listening());
	const uint16_t port = rx.localPort();
	CHECK(port != 0);

	Sacn tx;
	CHECK(tx.setup("127.0.0.1", false, port));
	CHECK(tx.active());

	DmxBuffer txBuf;
	txBuf.setChannel(1, 255, 1);
	txBuf.setChannel(2, 128, 1);
	txBuf.setChannel(3, 64, 1);

	// First pump sends immediately (initial snapshot).
	CHECK(tx.pumpSend(txBuf, 0.016f) == 1);
	CHECK(tx.packetsSent() == 1);

	// Unchanged within keepalive window does not resend.
	CHECK(tx.pumpSend(txBuf, 0.016f) == 0);
	CHECK(tx.packetsSent() == 1);

	// Keepalive after >= 1.0 s triggers a resend even when unchanged.
	CHECK(tx.pumpSend(txBuf, 1.05f) == 1);
	CHECK(tx.packetsSent() == 2);

	DmxBuffer rxBuf;
	uint16_t lastUniv = 0;
	const size_t got = rx.pollReceive(rxBuf, &lastUniv);
	CHECK(got >= 1);
	CHECK(lastUniv == 1);
	CHECK(rxBuf.channel(1, 1) == 255);
	CHECK(rxBuf.channel(2, 1) == 128);
	CHECK(rxBuf.channel(3, 1) == 64);

	// Dirty change after >= 25 ms triggers immediate send and RX sees new level.
	txBuf.setChannel(2, 222, 1);
	CHECK(tx.pumpSend(txBuf, 0.030f) == 1);
	CHECK(rx.pollReceive(rxBuf, &lastUniv) >= 1);
	CHECK(rxBuf.channel(2, 1) == 222);

	if (gFails) {
		std::fprintf(stderr, "%d checks failed\n", gFails);
		return 1;
	}
	std::printf("example-esp32-dmx MCU self-test ok\n");
	return 0;
}


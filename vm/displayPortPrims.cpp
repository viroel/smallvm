/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

// Compact SSD1306 display-port prototype. This intentionally avoids the
// Adafruit_SSD1306 library and implements only text output.

#include <Arduino.h>
#include <Wire.h>
#include <ctype.h>
#include <string.h>

#include "mem.h"
#include "interp.h"

#if defined(GPIO_DISPLAY_PORTS)

class DisplayPort {
public:
	DisplayPort() : sda(-1), scl(-1), address(0x3C), width(128), height(64), initialized(false) { }

	bool configure(int newSda, int newScl, int newAddress) {
		if ((newSda < 0) || (newScl < 0) || (newSda == newScl)) return false;
		sda = newSda;
		scl = newScl;
		if ((newAddress >= 0x03) && (newAddress <= 0x77)) address = newAddress;
		initialized = false;
		return begin();
	}

	bool begin() {
		if ((sda < 0) || (scl < 0)) return false;
		Wire.begin(sda, scl);
		Wire.setClock(400000);
		Wire.beginTransmission(address);
		if (Wire.endTransmission() != 0) return false;
		const uint8 initCommands[] = {
			0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40,
			0x8D, 0x14, 0x20, 0x00, 0xA1, 0xC8, 0xDA, 0x12,
			0x81, 0x8F, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF
		};
		for (uint8_t command : initCommands) commandByte(command);
		initialized = true;
		clear();
		return true;
	}

	void clear() {
		if (!initialized) return;
		for (int page = 0; page < 8; page++) {
			setPage(page);
			uint8_t zeros[16] = {0};
			for (int part = 0; part < 8; part++) writeData(zeros, sizeof(zeros));
		}
	}

	void writeLine(const char *text, int line) {
		const int scale = 2;
		const int pages = scale * 1; // 7-pixel font rendered across two pages
		if (!initialized || (line < 0) || (line >= (height / 8) / pages)) return;
		int firstPage = line * pages;
		int textLength = strlen(text);
		for (int pageOffset = 0; pageOffset < pages; pageOffset++) {
			setPage(firstPage + pageOffset);
			uint8_t bytes[16] = {0};
			for (int x = 0; x < width; x++) {
				int charIndex = x / (6 * scale);
				int column = (x % (6 * scale)) / scale;
				char c = (charIndex < textLength) ? text[charIndex] : ' ';
				int outputBit = 0;
				for (int bit = 0; bit < 8; bit++) {
					int sourceRow = ((pageOffset * 8) + bit) / scale;
					if ((column < 5) && (sourceRow < 7) && (glyphColumn(c, column) & (1 << sourceRow))) {
						outputBit |= (1 << bit);
					}
				}
				bytes[x % 16] = (uint8_t) outputBit;
				if ((x % 16) == 15) writeData(bytes, sizeof(bytes));
			}
		}
	}

	int status() const {
		if ((sda < 0) || (scl < 0)) return 0;
		return initialized ? 2 : 1;
	}

private:
	int sda, scl, address, width, height;
	bool initialized;

	void commandByte(uint8_t value) {
		Wire.beginTransmission(address);
		Wire.write((uint8_t) 0x00);
		Wire.write(value);
		Wire.endTransmission();
	}

	void setPage(int page) {
		commandByte(0xB0 | page);
		commandByte(0x00);
		commandByte(0x10);
	}

	void writeData(const uint8_t *data, int count) {
		Wire.beginTransmission(address);
		Wire.write((uint8_t) 0x40);
		Wire.write(data, count);
		Wire.endTransmission();
	}

	static uint8_t glyphColumn(char c, int column) {
		if (c >= 'a' && c <= 'z') c -= ('a' - 'A');
		const char *chars = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.:";
		const uint8_t font[][5] = {
			{0,0,0,0,0},{0x7E,0x11,0x11,0x7E,0},{0x7F,0x49,0x49,0x36,0},
			{0x3E,0x41,0x41,0x22,0},{0x7F,0x41,0x41,0x3E,0},{0x7F,0x49,0x49,0x41,0},
			{0x7F,0x09,0x09,0x01,0},{0x3E,0x41,0x49,0x7A,0},{0x7F,0x08,0x08,0x7F,0},
			{0,0x41,0x7F,0x41,0},{0x20,0x40,0x41,0x3F,0},{0x7F,0x08,0x14,0x63,0},
			{0x7F,0x40,0x40,0x40,0},{0x7F,0x06,0x18,0x06,0x7F},{0x7F,0x06,0x18,0x60,0x7F},
			{0x3E,0x41,0x41,0x3E,0},{0x7F,0x09,0x09,0x06,0},{0x3E,0x41,0x61,0x7E,0},
			{0x7F,0x09,0x19,0x66,0},{0x26,0x49,0x49,0x32,0},{0x01,0x7F,0x01,0x01,0},
			{0x3F,0x40,0x40,0x3F,0},{0x1F,0x20,0x40,0x20,0x1F},{0x7F,0x30,0x0C,0x30,0x7F},
			{0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},
			{0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0},{0x42,0x61,0x51,0x49,0x46},
			{0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},
			{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},{0x36,0x49,0x49,0x49,0x36},
			{0x06,0x49,0x49,0x29,0x1E},{0x08,0x08,0x08,0x08,0},{0x00,0x60,0x60,0,0},
			{0x00,0x36,0x36,0,0}
		};
		const char *match = strchr(chars, c);
		if (!match || column >= 5) return 0;
		return font[match - chars][column];
	}
};

static DisplayPort displayPort;

static OBJ primConfigureDisplay(int argCount, OBJ *args) {
	if ((argCount < 2) || !isInt(args[0]) || !isInt(args[1])) return falseObj;
	int sda = mapDigitalPinNum(obj2int(args[0]));
	int scl = mapDigitalPinNum(obj2int(args[1]));
	int address = (argCount > 2 && isInt(args[2])) ? obj2int(args[2]) : 0x3C;
	return displayPort.configure(sda, scl, address) ? trueObj : falseObj;
}

static OBJ primInitDisplay(int argCount, OBJ *args) {
	return displayPort.begin() ? trueObj : falseObj;
}

static OBJ primDisplayStatus(int argCount, OBJ *args) { return int2obj(displayPort.status()); }
static OBJ primClearDisplay(int argCount, OBJ *args) { displayPort.clear(); return falseObj; }

static OBJ primDisplayWriteLine(int argCount, OBJ *args) {
	if ((argCount < 2) || !IS_TYPE(args[0], StringType) || !isInt(args[1])) return falseObj;
	displayPort.writeLine(obj2str(args[0]), obj2int(args[1]));
	return falseObj;
}

static PrimEntry entries[] = {
	{"configure", primConfigureDisplay},
	{"init", primInitDisplay},
	{"status", primDisplayStatus},
	{"clear", primClearDisplay},
	{"writeLine", primDisplayWriteLine},
};

void addDisplayPortPrims() {
	addPrimitiveSet(DisplayPortPrims, "displayPorts", sizeof(entries) / sizeof(PrimEntry), entries);
}

#else

void addDisplayPortPrims() { }

#endif

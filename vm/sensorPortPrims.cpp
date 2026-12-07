/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

// ESP32 two-pin sensor port prototype.

#include <Arduino.h>
#include <ctype.h>
#include <string.h>

#include "mem.h"
#include "interp.h"

#if defined(GPIO_SENSOR_PORTS)

struct SensorPort {
	int triggerPin;
	int echoPin;
	char type[20];
	char model[24];
};

static SensorPort ports[3] = {
	{-1, -1, "", ""},
	{-1, -1, "", ""},
	{-1, -1, "", ""}
};

// Distance result codes. Positive values are centimeters.
// 400 means that no echo was received after all read attempts.
enum HCSR04Result {
	HCSR04_NO_ECHO = 400,
	HCSR04_INVALID_PORT = -1,
	HCSR04_NOT_CONFIGURED = -2,
	HCSR04_WRONG_SENSOR_TYPE = -3,
	HCSR04_WRONG_SENSOR_MODEL = -4
};

static int portIndex(OBJ portObj) {
	if (!IS_TYPE(portObj, StringType)) return -1;
	char c = (char) toupper((unsigned char) obj2str(portObj)[0]);
	if (c >= 'X' && c <= 'Z') return c - 'X';
	if (c < 'A' || c > 'C') return -1;
	return c - 'A';
}

static bool copyString(OBJ obj, char *dst, int dstSize) {
	if (!IS_TYPE(obj, StringType)) return false;
	const char *src = obj2str(obj);
	strncpy(dst, src, dstSize - 1);
	dst[dstSize - 1] = 0;
	return true;
}

static bool equalsIgnoreCase(const char *a, const char *b) {
	while (*a && *b) {
		if (tolower((unsigned char) *a) != tolower((unsigned char) *b)) return false;
		a++;
		b++;
	}
	return (*a == 0) && (*b == 0);
}

static OBJ primConfigurePort(int argCount, OBJ *args) {
	if ((argCount < 3) || !isInt(args[1]) || !isInt(args[2])) return falseObj;
	int index = portIndex(args[0]);
	if (index < 0) return falseObj;
	int trigger = mapDigitalPinNum(obj2int(args[1]));
	int echo = mapDigitalPinNum(obj2int(args[2]));
	if ((trigger < 0) || (echo < 0) || (trigger == echo)) return falseObj;
	ports[index].triggerPin = trigger;
	ports[index].echoPin = echo;
	setPinMode(trigger, OUTPUT);
	digitalWrite(trigger, LOW);
	setPinMode(echo, INPUT);
	return trueObj;
}

static OBJ primAssignSensor(int argCount, OBJ *args) {
	if (argCount < 3) return falseObj;
	int index = portIndex(args[0]);
	if (index < 0) return falseObj;
	if (!copyString(args[1], ports[index].type, sizeof(ports[index].type))) return falseObj;
	if (!copyString(args[2], ports[index].model, sizeof(ports[index].model))) return falseObj;
	return trueObj;
}

static OBJ primPortConfigured(int argCount, OBJ *args) {
	int index = (argCount > 0) ? portIndex(args[0]) : -1;
	return ((index >= 0) && (ports[index].triggerPin >= 0) && (ports[index].echoPin >= 0)) ? trueObj : falseObj;
}

static OBJ sensorString(int argCount, OBJ *args, bool model) {
	int index = (argCount > 0) ? portIndex(args[0]) : -1;
	if (index < 0) return newStringFromBytes("", 0);
	const char *value = model ? ports[index].model : ports[index].type;
	return newStringFromBytes(value, strlen(value));
}

static OBJ primSensorType(int argCount, OBJ *args) { return sensorString(argCount, args, false); }
static OBJ primSensorModel(int argCount, OBJ *args) { return sensorString(argCount, args, true); }

static OBJ primHCSR04Distance(int argCount, OBJ *args) {
	int index = (argCount > 0) ? portIndex(args[0]) : -1;
	if (index < 0) return int2obj(HCSR04_INVALID_PORT);
	SensorPort &port = ports[index];
	if ((port.triggerPin < 0) || (port.echoPin < 0)) return int2obj(HCSR04_NOT_CONFIGURED);
	if (!equalsIgnoreCase(port.type, "ultrasound") && !equalsIgnoreCase(port.type, "distance")) {
		return int2obj(HCSR04_WRONG_SENSOR_TYPE);
	}
	if (!equalsIgnoreCase(port.model, "HC-SR04") && !equalsIgnoreCase(port.model, "HCSR04")) {
		return int2obj(HCSR04_WRONG_SENSOR_MODEL);
	}

	// HC-SR04: trigger pulse followed by an echo pulse. Timeout is about 3 m.
	// A missed echo can be transient, so retry three times after the initial
	// attempt with a short quiet interval before reporting no echo.
	static const int maxAttempts = 3;
	static const unsigned long retryDelayUs = 60000;
	for (int attempt = 0; attempt < maxAttempts; attempt++) {
		digitalWrite(port.triggerPin, LOW);
		delayMicroseconds(2);
		digitalWrite(port.triggerPin, HIGH);
		delayMicroseconds(10);
		digitalWrite(port.triggerPin, LOW);
		unsigned long duration = pulseIn(port.echoPin, HIGH, 30000);
		if (duration != 0) return int2obj((int) (duration / 58));
		if (attempt + 1 < maxAttempts) delayMicroseconds(retryDelayUs);
	}
	return int2obj(HCSR04_NO_ECHO);
}

static PrimEntry entries[] = {
	{"configure", primConfigurePort},
	{"assign", primAssignSensor},
	{"configured", primPortConfigured},
	{"type", primSensorType},
	{"model", primSensorModel},
	{"hcsr04Distance", primHCSR04Distance},
};

void addSensorPortPrims() {
	addPrimitiveSet(SensorPortPrims, "sensorPorts", sizeof(entries) / sizeof(PrimEntry), entries);
}

#else

void addSensorPortPrims() { }

#endif

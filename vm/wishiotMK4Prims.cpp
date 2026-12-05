/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

// WishIoT MK4 primitive support.

#include "mem.h"
#include "interp.h"

#if defined(WISHIOT_MK4)

#include <WishiotMK.h>

static WishiotMK wishiotMK4(MK_MODEL_4_0);
static bool wishiotMK4Started = false;
static uint32 wishiotMK4PairingUntil = 0;

static bool wishiotMK4PairingActive() {
	if (!wishiotMK4PairingUntil) return false;
	return ((int32_t) (millisecs() - wishiotMK4PairingUntil)) < 0;
}

static bool ensureWishiotMK4() {
	if (!bleRunning) return false;
	if (!wishiotMK4Started) {
		// BLE_start() has already initialized NimBLE from vm.ino.
		wishiotMK4.begin(false);
		wishiotMK4Started = true;
	}
	return true;
}

static int wishiotMK4MotorChannel(OBJ motor) {
	if (!IS_TYPE(motor, StringType)) return -1;
	char name = obj2str(motor)[0];
	if (name >= 'a' && name <= 'd') name -= ('a' - 'A');
	if (name < 'A' || name > 'D') return -1;
	return name - 'A';
}

static OBJ primWishiotMK4Pair(int argCount, OBJ *args) {
	if (!ensureWishiotMK4()) return falseObj;
	// The pairing packet must be broadcast while the Mould King box is turned on.
	// connect(0) starts the advertisement without blocking the VM. The packet remains
	// on the air until another MK4 command replaces it.
	wishiotMK4.connect(0);
	wishiotMK4PairingUntil = millisecs() + 2000;
	return falseObj;
}

static OBJ primWishiotMK4Ready(int argCount, OBJ *args) {
	return ensureWishiotMK4() ? trueObj : falseObj;
}

static OBJ primWishiotMK4Pairing(int argCount, OBJ *args) {
	return wishiotMK4PairingActive() ? trueObj : falseObj;
}

static OBJ primWishiotMK4Status(int argCount, OBJ *args) {
	// 0 = unavailable, 1 = transmitter ready, 2 = pairing window active.
	if (!bleRunning) return int2obj(0);
	if (wishiotMK4PairingActive()) return int2obj(2);
	return wishiotMK4Started ? int2obj(1) : int2obj(0);
}

static OBJ primWishiotMK4SetMotor(int argCount, OBJ *args) {
	if (!ensureWishiotMK4()) return falseObj;
	int channel = wishiotMK4MotorChannel(args[0]);
	if ((channel < 0) || !isInt(args[1])) return falseObj;
	int speed = obj2int(args[1]);
	if (speed < -100) speed = -100;
	if (speed > 100) speed = 100;
	wishiotMK4.setMotor(channel, speed / 100.0f);
	return falseObj;
}

static OBJ primWishiotMK4StopAll(int argCount, OBJ *args) {
	if (!ensureWishiotMK4()) return falseObj;
	wishiotMK4.stopAll();
	return falseObj;
}

extern "C" void wishiotMK4StopAllFromVM() {
	// Called by the VM's hardware reset path. Do not initialize BLE as a side effect
	// of a reset; only stop the transmitter if this prototype was already used.
	if (wishiotMK4Started) wishiotMK4.stopAll();
}

static PrimEntry entries[] = {
	{"pair", primWishiotMK4Pair},
	{"ready", primWishiotMK4Ready},
	{"pairing", primWishiotMK4Pairing},
	{"status", primWishiotMK4Status},
	{"setMotor", primWishiotMK4SetMotor},
	{"stopAll", primWishiotMK4StopAll},
};

void addWishiotMK4Prims() {
	addPrimitiveSet(WishiotMK4Prims, "wishiotMK4", sizeof(entries) / sizeof(PrimEntry), entries);
}

#else

void addWishiotMK4Prims() { }

#endif

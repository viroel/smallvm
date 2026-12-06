(function () {
  'use strict';
  if (!window.AndroidBle) return;

  const pending = new Map();
  let nextId = 1;
  let notificationHandler = null;
  window.AndroidBleCallbacks = window.AndroidBleCallbacks || {};

  function nativeCall(method, args) {
    const id = String(nextId++);
    return new Promise((resolve, reject) => {
      pending.set(id, { resolve, reject });
      window.AndroidBle[method](id, ...(args || []));
    });
  }

  window.AndroidBleCallbacks.resolve = (id, value) => {
    const item = pending.get(String(id));
    if (!item) return;
    pending.delete(String(id));
    item.resolve(value);
  };
  window.AndroidBleCallbacks.reject = (id, message) => {
    const item = pending.get(String(id));
    if (!item) return;
    pending.delete(String(id));
    item.reject(new Error(message || 'Android BLE operation failed'));
  };
  window.AndroidBleCallbacks.notify = (base64) => {
    if (!notificationHandler) return;
    const raw = atob(base64);
    const bytes = new Uint8Array(raw.length);
    for (let i = 0; i < raw.length; i++) bytes[i] = raw.charCodeAt(i);
    notificationHandler({ target: { value: new DataView(bytes.buffer) } });
  };
  window.AndroidBleCallbacks.disconnected = () => {
    if (window.AndroidBleDevice?._disconnectHandler) {
      window.AndroidBleDevice._disconnectHandler({});
    }
    // Clear the browser transport buffers immediately. The MicroBlocks
    // runtime will then observe the closed webBLE port on its next step and
    // return the Connect menu to its normal state.
    if (typeof GP_closeSerialPort === 'function') GP_closeSerialPort();
  };

  class Characteristic {
    constructor(uuid) { this.uuid = uuid; }
    startNotifications() { return nativeCall('startNotifications', [this.uuid]).then(() => this); }
    addEventListener(name, handler) {
      if (name === 'characteristicvaluechanged') notificationHandler = handler;
    }
    writeValueWithoutResponse(data) {
      const bytes = data instanceof Uint8Array ? data : new Uint8Array(data);
      let binary = '';
      for (const byte of bytes) binary += String.fromCharCode(byte);
      return nativeCall('write', [this.uuid, btoa(binary)]);
    }
  }
  class Service {
    getCharacteristic(uuid) { return Promise.resolve(new Characteristic(uuid)); }
  }
  class GattServer {
    connect() { return nativeCall('connect', []).then(() => this); }
    disconnect() { return nativeCall('disconnect', []); }
    getPrimaryService() { return Promise.resolve(new Service()); }
  }
  class Device {
    constructor() { this.gatt = new GattServer(); }
    addEventListener(name, handler) {
      if (name === 'gattserverdisconnected') this._disconnectHandler = handler;
    }
  }

  Object.defineProperty(navigator, 'bluetooth', {
    configurable: true,
    value: { requestDevice: () => nativeCall('requestDevice', []).then(() => {
      window.AndroidBleDevice = new Device();
      return window.AndroidBleDevice;
    }) }
  });
})();

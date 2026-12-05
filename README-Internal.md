# Internal Development Notes

This document records the WishIoT ESP32 and MicroBlocks browser/local IDE setup developed in this session.

## Repository and branches

The working repository is:

```text
/home/dviroel/Arduino/smallvm
```

The prototype work is on the `wishiot` branch. The related WishIoT motor library is expected at:

```text
/home/dviroel/Arduino/wishiotmk
```

The ESP32 PlatformIO environment is `esp32-wishiot`.

## Build the ESP32 firmware

The WishIoT environment enables:

- `BLE_IDE`
- `WISHIOT_MK4`
- `GPIO_SENSOR_PORTS`
- `GPIO_DISPLAY_PORTS`

Build the firmware:

```bash
cd /home/dviroel/Arduino/smallvm
PLATFORMIO_CORE_DIR=/home/dviroel/.platformio \
  ./venv/bin/pio run -e esp32-wishiot
```

Upload over USB, replacing the device path if necessary:

```bash
PLATFORMIO_CORE_DIR=/home/dviroel/.platformio \
  ./venv/bin/pio run -e esp32-wishiot \
  -t upload --upload-port /dev/ttyACM0
```

If PlatformIO reports that `/home/dviroel/.platformio` is read-only, fix ownership/permissions for that directory or use a writable PlatformIO core directory. The `PLATFORMIO_CORE_DIR` override is useful when the default PlatformIO location is not writable.

The WishIoT firmware keeps BLE enabled for the `WISHIOT_MK4` build. A persisted `_BLE_DISABLED_` flag is ignored and removed when BLE is configured.

## Build the local desktop IDE

Close any running local MicroBlocks IDE before rebuilding because the executable may be locked or held open.

Build the Linux IDE from the repository root:

```bash
cd /home/dviroel/Arduino/smallvm
./build.sh --system=linux64bit
```

The resulting executable is:

```text
/home/dviroel/Arduino/smallvm/apps/ublocks-linux64bit
```

## Run the local IDE with personal libraries

The native IDE can automatically import the `Personal ESP32` library when started with `--personal-libraries`.

Run it from the `gp` directory:

```bash
cd /home/dviroel/Arduino/smallvm/gp
../apps/ublocks-linux64bit runtime/lib/* loadIDE.gp - --personal-libraries
```

The `-` is important. It separates GP/IDE arguments from the operating-system command-line arguments. Passing `--personal-libraries` directly to the executable causes an error such as `File not found: --personal-libraries`.

Personal libraries are stored in:

```text
/home/dviroel/Arduino/smallvm/Libraries/WorkInProgress/
```

The current prototype libraries include:

- `Personal ESP32.ubl`
- `WishIoT MK4.ubl`
- `ESP32 Sensor Ports.ubl`
- `ESP32 Display Port.ubl`

## Personal libraries in the browser IDE

The browser build embeds the complete `Libraries` directory. The browser IDE startup code also automatically imports `Personal ESP32`, which imports its dependencies:

- WishIoT MK4
- ESP32 Sensor Ports
- ESP32 Display Port

After changing a library or IDE startup code, rebuild the browser IDE and redeploy it. A browser project starts with a new project, so libraries must either be imported at startup or manually added to the project.

## Build the browser IDE

The browser IDE is built with Emscripten. Verify that `emcc` is available:

```bash
emcc --version
```

On Fedora, install it with:

```bash
sudo dnf install emscripten
```

If Emscripten was installed with `emsdk`, activate it before building:

```bash
source /path/to/emsdk/emsdk_env.sh
```

Build the browser files:

```bash
cd /home/dviroel/Arduino/smallvm/chromeApp/emscripten
./buildEmcc.sh
```

The generated browser files are written to:

```text
/home/dviroel/Arduino/smallvm/chromeApp/webapp/
```

The build script was adjusted so missing optional precompiled firmware images do not stop the browser IDE build. Those images are only needed for browser-based firmware-installation features.

## Deploy the browser IDE to the remote server

The deployment script is:

```text
/home/dviroel/Arduino/smallvm/deploy-browser-ide.sh
```

It builds the browser IDE, copies it to `dviroel@192.168.50.53:/tmp/microblocks`, updates `/var/www/microblocks`, and restarts Apache only when files changed.

Run it with:

```bash
cd /home/dviroel/Arduino/smallvm
./deploy-browser-ide.sh
```

The script requires local `emcc`, `rsync`, and `ssh`. The remote Raspberry Pi requires `rsync` and Apache. The destination can be overridden:

```bash
REMOTE_HOST=pi@192.168.1.50 \
REMOTE_DOCUMENT_ROOT=/var/www/microblocks \
./deploy-browser-ide.sh
```

## Configure Apache HTTPS on the Raspberry Pi

Install Apache, SSL support, and rsync:

```bash
sudo apt update
sudo apt install apache2 openssl rsync
```

Install the deployed files:

```bash
sudo mkdir -p /var/www/microblocks
sudo cp -a /tmp/microblocks/. /var/www/microblocks/
sudo chown -R www-data:www-data /var/www/microblocks
```

Create a self-signed certificate. Replace `192.168.50.53` with the Pi's actual IP address:

```bash
sudo mkdir -p /etc/apache2/ssl

sudo openssl req -x509 -nodes -days 365 \
  -newkey rsa:2048 \
  -keyout /etc/apache2/ssl/microblocks.key \
  -out /etc/apache2/ssl/microblocks.crt \
  -subj "/CN=192.168.50.53" \
  -addext "subjectAltName=IP:192.168.50.53"

sudo chmod 600 /etc/apache2/ssl/microblocks.key
```

Create `/etc/apache2/sites-available/microblocks.conf`:

```apache
<VirtualHost *:443>
    ServerName 192.168.50.53
    DocumentRoot /var/www/microblocks

    SSLEngine on
    SSLCertificateFile /etc/apache2/ssl/microblocks.crt
    SSLCertificateKeyFile /etc/apache2/ssl/microblocks.key

    <Directory /var/www/microblocks>
        Options Indexes
        AllowOverride None
        Require all granted
    </Directory>
</VirtualHost>
```

Enable HTTPS and restart Apache:

```bash
sudo a2enmod ssl
sudo a2ensite microblocks.conf
sudo apache2ctl configtest
sudo systemctl restart apache2
```

If UFW is enabled:

```bash
sudo ufw allow 443/tcp
```

Open the IDE from a browser:

```text
https://192.168.50.53/microblocks.html
```

The self-signed certificate causes a browser warning. Accept the certificate exception. HTTPS is required because the browser IDE uses WebSerial/WebBluetooth APIs.

## Local web server alternatives

For interface-only testing, the browser files can be served over HTTP:

```bash
cd /home/dviroel/Arduino/smallvm/chromeApp/webapp
python3 -m http.server 8000 --bind 0.0.0.0
```

Access it with:

```text
http://SERVER_IP:8000/microblocks.html
```

The web IDE intentionally redirects HTTP to HTTPS in `microblocks.html`, because WebSerial requires a secure context. Therefore plain Python HTTP serving is not sufficient for ESP32 USB/BLE communication.

The repository also documents the Node.js `local-web-server` package:

```bash
npm install --global local-web-server
cd /home/dviroel/Arduino/smallvm/chromeApp/webapp
ws --https --hostname 0.0.0.0 --port 8000
```

## SELinux and Apache troubleshooting

On Fedora/RHEL systems, restore the expected SELinux labels after copying browser files:

```bash
sudo restorecon -Rv /var/www/microblocks
sudo chmod -R a+rX /var/www/microblocks
```

Check Apache configuration and logs:

```bash
sudo apachectl configtest
sudo systemctl status httpd
sudo tail -n 50 /var/log/httpd/error_log
```

On Debian/Raspberry Pi OS, use the equivalent service and log commands:

```bash
sudo apache2ctl configtest
sudo systemctl status apache2
sudo tail -n 50 /var/log/apache2/error.log
```

If Apache reports:

```text
AH00072: make_sock: could not bind to address 0.0.0.0:80
```

another service owns port 80. Find it with:

```bash
sudo ss -ltnp | grep ':80'
```

Stop the conflicting Python server, Nginx, or other HTTP service. If only HTTPS is required, disable the HTTP listener and use port 443.

## Browser BLE and USB limitations

The browser uses the Bluetooth or USB adapter of the computer running the browser, not the computer serving the web page.

Therefore:

- If the browser runs on another PC, the ESP32 must be connected to or within BLE range of that PC.
- If the browser runs on the Raspberry Pi, the Pi needs its own USB/Bluetooth access to the ESP32.
- Serving the IDE from the Pi does not make the Pi's USB device remotely available to another computer's browser.

Use Chrome or Edge, HTTPS, and allow the browser's Bluetooth/serial permission prompt.

## Manual-send behavior in the IDE

The IDE was changed so that:

- Dragging or editing blocks updates only the local project.
- Clicking or double-clicking blocks does not upload or start them.
- Play uploads the current project and starts it.
- Stop stops/resets the board without uploading the current project.

Rebuild the local IDE or browser IDE after changing these IDE sources.

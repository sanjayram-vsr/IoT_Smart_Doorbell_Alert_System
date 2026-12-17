# IoT Smart Doorbell Alert System (ESP32-CAM + Telegram)

A real-time IoT smart doorbell built with an **AI-Thinker ESP32-CAM (OV2640)**. When a visitor presses the doorbell push button, the system briefly rings an optional indoor buzzer, fires the onboard Flash LED, captures a VGA (`640×480`) JPEG photo, and sends it directly to **Telegram** over HTTPS with an **NTP-synced IST timestamp** and anti-spam cooldown.

---

## Features

- **Instant Telegram Photo Alerts:** Streams JPEG frames directly to the official Telegram Bot API (`sendPhoto`) over HTTPS using `WiFiClientSecure` in 1024-byte chunks—no third-party server or paid API required.
- **Flash-Assisted Capture:** Fires the onboard LED (`GPIO 4`) for 200 ms and discards one stale buffered frame before taking a fresh photo.
- **NTP-Synced Timestamps:** Attaches the live Indian Standard Time (IST / UTC+5:30) date and time to every visitor alert via `pool.ntp.org`.
- **Indoor Chime Support:** Drives an optional 5V active buzzer (`GPIO 14`) for immediate audio feedback inside the home.
- **Anti-Spam Cooldown & Debounce:** Includes a 50 ms button debounce and a 10-second cooldown between alerts to prevent repeated triggers.
- **Wi-Fi Auto-Reconnect:** Disables Wi-Fi sleep (`WiFi.setSleep(false)`) and automatically reconnects if the network drops.

---

## Hardware Required

- **AI-Thinker ESP32-CAM** (OV2640 2MP camera module)
- **FTDI (USB-to-TTL) Adapter** *(or ESP32-CAM-MB USB programmer shield)*
- **Momentary Push Button** (doorbell switch)
- **5V Active Buzzer** *(optional, for indoor chime)*
- **400-Point Solderless Breadboard & Male-to-Female Jumper Wires**
- **5V / 2A Power Supply** (dedicated wall adapter recommended to prevent brownouts)

---

## Programming Connections (FTDI Adapter to ESP32-CAM)

Because the AI-Thinker ESP32-CAM does not have a built-in USB port, use an **FTDI (USB-to-TTL)** adapter to upload the code.

> **Important:** Set the voltage jumper on your FTDI adapter to **5V** when powering the ESP32-CAM's `5V` pin.

| FTDI Adapter Pin | ESP32-CAM Pin | Notes |
| :--- | :--- | :--- |
| **5V (VCC)** | **5V** | Power supply for the board |
| **GND** | **GND** | Common ground |
| **TX** | **U0R (RX / GPIO 3)** | Transmit → Receive (crossed) |
| **RX** | **U0T (TX / GPIO 1)** | Receive → Transmit (crossed) |

---

## Doorbell Circuit Connections (Normal Operation)

| Component | Component Pin | ESP32-CAM Pin | Notes |
| :--- | :--- | :--- | :--- |
| **Push Button** | Pin 1 | **GPIO 13** | Uses internal `INPUT_PULLUP` (no external resistor needed) |
| **Push Button** | Pin 2 | **GND** | Common ground |
| **5V Active Buzzer** *(Optional)* | Positive (`+`) | **GPIO 14** | Indoor doorbell chime |
| **5V Active Buzzer** *(Optional)* | Negative (`-`) | **GND** | Common ground |
| **Onboard Flash LED** | Internal | **GPIO 4** | Built-in; no external wiring needed |

---

## Telegram Bot Setup

1. Open Telegram, search for **@BotFather**, and send `/newbot`.
2. Follow the prompts to pick a display name and a username ending in `bot`. Copy the **HTTP API Token**.
3. Open your new bot's chat via the link from BotFather, tap **Start**, and send any short message (e.g., `hello`).
4. Open this URL in your browser (replace `YOUR_BOT_TOKEN`):
   ```text
   https://api.telegram.org/botYOUR_BOT_TOKEN/getUpdates
   ```
5. Copy the numeric `"id"` inside `"chat":{"id":...}`—this is your **Chat ID**. *(Alternatively, search for **@userinfobot** on Telegram and tap **Start** to get your ID.)*

> **Security Note:** Never commit your real Wi-Fi password, Bot Token, or Chat ID to a public repository. Keep placeholder strings in the committed `.ino` file.

---

## Software Setup (Arduino IDE)

1. Install the **ESP32 board package** (by Espressif Systems) via **Boards Manager** using the URL:
   ```text
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
2. Open the project sketch (`.ino` file).
3. Replace the placeholder credentials with your own **2.4 GHz** Wi-Fi and Telegram details:
   ```cpp
   const char* ssid     = "YOUR_WIFI_NAME";      // Must be 2.4 GHz Wi-Fi
   const char* password = "YOUR_WIFI_PASSWORD";
   const char* botToken = "YOUR_BOT_TOKEN";      // From @BotFather
   const char* chatId   = "YOUR_CHAT_ID";        // Numeric Chat ID
   ```
4. Under **Tools**, select:
   - **Board:** `AI Thinker ESP32-CAM`
   - **Partition Scheme:** `Huge APP (3MB No OTA/1MB SPIFFS)`
   - **Port:** Your FTDI adapter's COM port

---

## Switching from Boot Mode (Upload) to Normal Mode (Run)

To flash firmware onto the ESP32-CAM using an FTDI adapter, you must enter **Boot Mode** to upload and then switch back to **Normal Mode** so the program runs.

### Step 1: Enter Boot Mode (Before Uploading)
1. Connect a jumper wire between **`IO0` (GPIO 0)** and **`GND`** on the ESP32-CAM.
2. Plug the FTDI adapter into your PC's USB port and press the **RST** button once on the back of the ESP32-CAM.
3. Click **Upload** in Arduino IDE. *(If it stalls on `Connecting...`, press **RST** briefly while keeping `IO0` connected to `GND`.)*

### Step 2: Switch to Normal Mode (After Uploading)
1. **Disconnect the jumper wire** between **`IO0`** and **`GND`** (leave `IO0` unconnected).
2. Open the Arduino IDE **Serial Monitor** and set the baud rate to **115200**.
3. Press the **RST** button on the ESP32-CAM once to boot into your uploaded program.
4. Confirm the Serial Monitor prints `Wi-Fi connected!` and `Telegram Smart Doorbell Ready! Press button on GPIO 13...`.

---

## Troubleshooting

- **Upload stalls at `Connecting.....`:** Ensure `IO0` is connected to `GND` during upload and press `RST` briefly. Remember to remove the `IO0`–`GND` wire after uploading so the board boots into normal mode.
- **Brownout / random resets:** The board needs a stable **5V / 2A** supply when Wi-Fi and the Flash LED fire together. Use a dedicated 5V/2A charger instead of a weak PC USB port.
- **Wi-Fi fails to connect:** The ESP32-CAM only supports **2.4 GHz Wi-Fi** (not 5 GHz). Check your router or hotspot band.
- **No photo arrives on Telegram:** Make sure you tapped **Start** inside your bot's chat first, and check the Serial Monitor (`115200` baud) for `SUCCESS: Photo delivered to Telegram!`.

---

## License

This project is licensed under the MIT License.
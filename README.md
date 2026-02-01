# ESP32 RFID Access Control System with Touch TFT UI

A modern **RFID-based access control system** built with **ESP32**, featuring a **2.8" ILI9341 touchscreen**, **RC522 RFID reader**, and a **custom-designed user interface**.

This project demonstrates a real-world embedded system with clean architecture, touch-based UX, and secure access control logic.

---

## 📸 Screenshots

| Scan Screen | Hidden Admin Panel | Remove Card Screen |
|------------|-------------------|-------------------|
| ![](1.jpg) | ![](2.jpg) | ![](3.jpg) |

---

## ✨ Features

### 🔐 RFID Access Control
- Supports **up to 4 RFID cards**
- 4-byte UID (MIFARE Classic)
- Fast authorization check
- Unauthorized access attempts are logged

---

### 🖥️ Touchscreen Interface (ILI9341)
- Fully custom UI (no UI frameworks)
- Modern **dark-themed design**
- Soft scan animation
- Optimized for ESP32 performance

---

### 🕵️ Hidden Admin Panel
- **Triple-tap on the top title area** opens admin login
- Admin panel is **not visible** during normal use
- PIN-protected access with masked input (`****`)

---

### 🛠️ Admin Features
- ➕ Add new RFID card by scanning
- ➖ Remove existing cards **from a selectable list**
- No need to scan the card again to remove it
- Card capacity indicator (example: `2 / 4`)

---

### 📜 Access Logs
- Stores the **last 10 access attempts**
- Displays:
  - Card UID
  - Access result (Granted / Denied)
- Color-coded results for clarity

---

### 🎨 UI / UX Highlights
- Carefully chosen, eye-friendly color palette
- Rounded cards and buttons
- Hidden navigation (back arrow only when needed)
- PIN digits are shown as `*` inside the input box

---

### ⚡ Startup Behavior
- Device **boots directly into SCAN mode**
- User can return to the main menu using the top-left back arrow
- Designed for real access control usage (no idle menu)

---

## 🧩 Hardware Used

- **ESP32 Dev Module**
- **RC522 RFID Reader**
- **2.8” SPI TFT Touchscreen (ILI9341 + XPT2046)**
- MIFARE Classic RFID cards

---

## 📦 Libraries Used

- `MFRC522` – RFID reader library
- `Adafruit_GFX` – Graphics core
- `Adafruit_ILI9341` – TFT display driver
- `XPT2046_Touchscreen` – Touch controller

All dependencies are managed via **PlatformIO**.

---

## 🗂️ Project Structure

├── src/
│   └── main.cpp
├── lib/
│   └── AccessControl/
│       ├── AccessControl.h
│       └── AccessControl.cpp
├── 1.jpg
├── 2.jpg
├── 3.jpg
└── platformio.ini

---

## 🧠 Design Philosophy

- No EEPROM / flash usage (RAM-only for learning and testing)
- Clear separation of concerns:
  - UI logic
  - RFID handling
  - Access control logic
- Easy to extend with:
  - EEPROM or NVS storage
  - Relay-based door lock
  - Network logging
  - Role-based access

---

## 🚀 Possible Improvements
- Persistent card storage (EEPROM / NVS)
- Door lock relay output
- Change admin PIN from UI
- Multiple admin levels
- Buzzer / sound feedback
- Wi-Fi or MQTT logging


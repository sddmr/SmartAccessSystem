#include <Arduino.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <XPT2046_Touchscreen.h>

#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSans9pt7b.h>

#include "AccessControl.h"

// ---------------- PINS ----------------
#define TFT_CS   15
#define TFT_DC   2
#define TFT_RST  4

#define TOUCH_CS  5
#define TOUCH_IRQ 27

#define RFID_SS   16
#define RFID_RST  32

static constexpr int PIN_SCK  = 18;
static constexpr int PIN_MISO = 19;
static constexpr int PIN_MOSI = 23;

// Touch calibration (senin değerler)
#define X_MIN 3657
#define X_MAX 676
#define Y_MIN 3455
#define Y_MAX 569

// ---------------- Objects ----------------
Adafruit_ILI9341 tft(TFT_CS, TFT_DC, TFT_RST);
XPT2046_Touchscreen ts(TOUCH_CS, TOUCH_IRQ);
MFRC522 rfid(RFID_SS, RFID_RST);
AccessControl accessCtrl;

// ---------------- UI helpers ----------------
struct Button { int x,y,w,h; const char* label; };

static bool hit(const Button& b, int x, int y){
  return (x>=b.x && x<b.x+b.w && y>=b.y && y<b.y+b.h);
}

static void uidToHex(const uint8_t uid[4], char out[12]){
  static const char* hex="0123456789ABCDEF";
  int k=0;
  for(int i=0;i<4;i++){
    out[k++] = hex[(uid[i]>>4)&0xF];
    out[k++] = hex[uid[i]&0xF];
    if(i!=3) out[k++]=' ';
  }
  out[k]=0;
}

// ---------------- Theme ----------------
static uint16_t C_BG, C_BG2, C_CARD, C_CARD2, C_ACC, C_MINT, C_TEXT, C_SUB, C_STROKE, C_BAD;

static uint16_t blend565(uint16_t a, uint16_t b, uint8_t t){
  uint8_t ar = ((a >> 11) & 0x1F) * 255 / 31;
  uint8_t ag = ((a >> 5)  & 0x3F) * 255 / 63;
  uint8_t ab = (a & 0x1F) * 255 / 31;

  uint8_t br = ((b >> 11) & 0x1F) * 255 / 31;
  uint8_t bg = ((b >> 5)  & 0x3F) * 255 / 63;
  uint8_t bb = (b & 0x1F) * 255 / 31;

  uint8_t cr = (uint16_t(ar) * (255 - t) + uint16_t(br) * t) / 255;
  uint8_t cg = (uint16_t(ag) * (255 - t) + uint16_t(bg) * t) / 255;
  uint8_t cb = (uint16_t(ab) * (255 - t) + uint16_t(bb) * t) / 255;

  return tft.color565(cr,cg,cb);
}

static void initTheme(){
  C_BG     = tft.color565(12, 15, 28);
  C_BG2    = tft.color565(18, 26, 44);
  C_CARD   = tft.color565(26, 36, 58);
  C_CARD2  = tft.color565(32, 46, 74);

  C_ACC    = tft.color565(56, 189, 248);

  // ✅ Daha canlı ama neon değil:
  C_MINT   = tft.color565(52, 211, 153);   // soft canlı yeşil
  C_BAD    = tft.color565(239, 68, 68);    // soft canlı kırmızı

  C_TEXT   = tft.color565(226, 232, 240);
  C_SUB    = tft.color565(148, 163, 184);
  C_STROKE = blend565(C_ACC, C_TEXT, 80);
}

static void drawBackground(){
  for(int y=0; y<240; y++){
    uint8_t t = (uint32_t)y * 180 / 239;
    tft.drawFastHLine(0, y, 320, blend565(C_BG, C_BG2, t));
  }
  uint16_t bar = blend565(C_BG2, C_CARD2, 120);
  tft.fillRect(0, 0, 320, 46, bar);
  tft.drawFastHLine(0, 46, 320, blend565(C_STROKE, C_BG, 120));
}

static void drawTitle(const char* s){
  tft.setTextColor(C_TEXT);
  tft.setFont(&FreeSansBold9pt7b);

  int16_t x1, y1; uint16_t w, h;
  tft.getTextBounds(s, 0, 0, &x1, &y1, &w, &h);

  int x = (320 - (int)w) / 2;
  int y = 30;

  tft.setCursor(x, y);
  tft.print(s);

  tft.setFont(nullptr);
}

static void drawCard(int x,int y,int w,int h){
  tft.fillRoundRect(x,y,w,h,16, C_CARD);
  tft.drawRoundRect(x,y,w,h,16, blend565(C_STROKE, C_BG, 160));
  tft.fillRoundRect(x+2,y+2,w-4,18,14, blend565(C_CARD2, C_BG2, 80));
}

static void drawBtnSoft(const Button& b, uint16_t fill, uint16_t textColor){
  tft.fillRoundRect(b.x,b.y,b.w,b.h,14, fill);
  tft.drawRoundRect(b.x,b.y,b.w,b.h,14, blend565(C_STROKE, fill, 140));
  tft.fillRoundRect(b.x+10, b.y+b.h-6, b.w-20, 3, 2, blend565(C_ACC, fill, 80));

  tft.setTextColor(textColor);
  tft.setFont(&FreeSansBold9pt7b);

  int16_t x1, y1; uint16_t w, h;
  tft.getTextBounds(b.label, 0, 0, &x1, &y1, &w, &h);

  int tx = b.x + (b.w - (int)w)/2;
  int ty = b.y + (b.h + (int)h)/2 - 2;
  tft.setCursor(tx, ty);
  tft.print(b.label);

  tft.setFont(nullptr);
}

static void drawBackIcon(){
  int x = 14, y = 8, h = 32;
  int cx = x + 12;
  int cy = y + h/2;
  tft.fillTriangle(cx, cy, cx+10, cy-8, cx+10, cy+8, C_TEXT);
  tft.fillRect(cx+10, cy-2, 12, 4, C_TEXT);
}

// ---------------- Touch ----------------
static bool readTouch(int &x, int &y){
  if(!ts.touched()) return false;
  TS_Point p = ts.getPoint();
  int tx = map(p.x, X_MIN, X_MAX, 0, 320);
  int ty = map(p.y, Y_MIN, Y_MAX, 0, 240);
  x = constrain(tx, 0, 319);
  y = constrain(ty, 0, 239);
  while(ts.touched()) delay(10);
  delay(60);
  return true;
}

// ---------------- Logs (last 10) ----------------
struct LogItem { char uid[12]; bool granted; };
static LogItem logs[10];
static uint8_t logCount = 0;

static void pushLog(const uint8_t uid[4], bool granted){
  char s[12]; uidToHex(uid, s);
  if(logCount < 10){
    strcpy(logs[logCount].uid, s);
    logs[logCount].granted = granted;
    logCount++;
  } else {
    for(int i=1;i<10;i++) logs[i-1]=logs[i];
    strcpy(logs[9].uid, s);
    logs[9].granted = granted;
  }
}

// ---------------- App State ----------------
enum Screen { SCR_MENU, SCR_PIN, SCR_ADMIN, SCR_SCAN, SCR_ADD, SCR_REMOVE, SCR_LOGS, SCR_RESULT };
static Screen screen = SCR_SCAN;                 // ✅ açılış default
static Screen returnAfterResult = SCR_SCAN;

static const char* ADMIN_PIN = "1234";
static char pinBuf[8] = {0};
static uint8_t pinLen = 0;

static unsigned long resultUntil = 0;

// Secret triple tap
static uint8_t titleTapCount = 0;
static unsigned long titleTapWindowStart = 0;

// ---------------- Buttons ----------------
static Button bScan   = {52,  82, 216, 48, "SCAN CARD"};
static Button bLogs   = {52, 142, 216, 48, "LOGS"};

static Button bAdd    = {52,  98, 216, 48, "ADD CARD"};
static Button bRemove = {52, 158, 216, 48, "REMOVE CARD"};

// PIN UI
static Button k1={40,92,70,32,"1"},  k2={125,92,70,32,"2"},  k3={210,92,70,32,"3"};
static Button k4={40,130,70,32,"4"}, k5={125,130,70,32,"5"}, k6={210,130,70,32,"6"};
static Button k7={40,168,70,32,"7"}, k8={125,168,70,32,"8"}, k9={210,168,70,32,"9"};
static Button kDel={40,206,70,32,"DEL"}, k0={125,206,70,32,"0"}, kOk={210,206,70,32,"OK"};

// PIN box area
static const int PIN_BOX_X=70, PIN_BOX_Y=62, PIN_BOX_W=180, PIN_BOX_H=26;

static void drawPinStars(){
  tft.fillRoundRect(PIN_BOX_X, PIN_BOX_Y, PIN_BOX_W, PIN_BOX_H, 10, blend565(C_CARD2, C_BG2, 120));
  tft.drawRoundRect(PIN_BOX_X, PIN_BOX_Y, PIN_BOX_W, PIN_BOX_H, 10, blend565(C_STROKE, C_BG, 180));

  tft.setFont(&FreeSansBold9pt7b);
  tft.setTextColor(C_TEXT);

  int totalW = pinLen * 10;
  int sx = PIN_BOX_X + (PIN_BOX_W - totalW)/2;
  int sy = PIN_BOX_Y + 20;

  tft.setCursor(sx, sy);
  for(int i=0;i<pinLen;i++) tft.print("*");

  tft.setFont(nullptr);
}

// ---------------- Screens ----------------
static void drawMenu(){
  drawBackground();
  drawTitle("MENU");

  drawCard(24, 60, 272, 164);

  tft.setFont(&FreeSans9pt7b);
  tft.setTextColor(C_SUB);
  tft.setCursor(46, 92);
  tft.setFont(nullptr);

  drawBtnSoft(bScan,  blend565(C_ACC, C_CARD2, 80), C_BG);
  drawBtnSoft(bLogs,  blend565(C_CARD2, C_BG2, 40), C_TEXT);
}

static void drawLogs(){
  drawBackground();
  drawTitle("LOGS");
  drawBackIcon();

  drawCard(16, 58, 288, 172);

  tft.setFont(&FreeSans9pt7b);
  for(int i=0;i<logCount;i++){
    int y = 86 + i*14;
    tft.setCursor(30, y);

    tft.setTextColor(logs[i].granted ? C_MINT : C_BAD);
    tft.print(logs[i].granted ? "OK " : "NO ");

    tft.setTextColor(C_TEXT);
    tft.print(logs[i].uid);
  }
  tft.setFont(nullptr);
}

static void drawPin(){
  drawBackground();
  drawTitle(" ");
  drawBackIcon();

  drawCard(24, 52, 272, 182);
  drawPinStars();

  auto kb = [&](const Button& b){
    drawBtnSoft(b, blend565(C_CARD2, C_BG2, 40), C_TEXT);
  };
  kb(k1); kb(k2); kb(k3);
  kb(k4); kb(k5); kb(k6);
  kb(k7); kb(k8); kb(k9);

  drawBtnSoft(kDel, blend565(C_BAD, C_CARD2, 120), C_BG);
  kb(k0);
  drawBtnSoft(kOk,  blend565(C_MINT, C_CARD2, 120), C_BG);
}

static void drawAdmin(){
  drawBackground();
  drawTitle(" ");
  drawBackIcon();

  drawCard(24, 60, 272, 164);

  tft.setFont(&FreeSans9pt7b);
  tft.setTextColor(C_SUB);
  tft.setCursor(46, 92);
  tft.print("Manage cards");
  tft.setFont(nullptr);

  drawBtnSoft(bAdd,    blend565(C_MINT, C_CARD2, 120), C_BG);
  drawBtnSoft(bRemove, blend565(C_BAD,  C_CARD2, 120), C_BG);
}

static void drawScanLike(const char* hint){
  drawBackground();
  drawTitle("SCAN");
  drawBackIcon();

  drawCard(24, 60, 272, 164);

  tft.setFont(&FreeSansBold9pt7b);
  tft.setTextColor(C_TEXT);
  tft.setCursor(46, 92);
  tft.print(hint);
  tft.setFont(nullptr);

  tft.fillRoundRect(56, 130, 208, 68, 16, blend565(C_CARD2, C_BG2, 60));
  tft.drawRoundRect(56, 130, 208, 68, 16, blend565(C_STROKE, C_BG, 180));
}

static void animateScan(){
  static unsigned long last=0;
  static int phase=0;
  if(millis()-last < 70) return;
  last = millis();
  phase = (phase + 1) % 60;

  const int x=56, y=130, w=208, h=68;

  tft.fillRoundRect(x+2, y+2, w-4, h-4, 14, blend565(C_CARD2, C_BG2, 60));

  tft.setFont(&FreeSans9pt7b);
  tft.setTextColor(C_SUB);
  tft.setCursor(x+18, y+26);
  tft.print("Reading");
  tft.setCursor(x+98, y+26);
  int d = (phase/10)%3;
  if(d==0) tft.print(".");
  if(d==1) tft.print("..");
  if(d==2) tft.print("...");
  tft.setFont(nullptr);

  int baseY = y + 48;
  for(int i=0;i<w-40;i++){
    float a = (i + phase) * 0.18f;
    int yy = baseY + (int)(sin(a)*6.0f);
    tft.drawPixel(x+20+i, yy, blend565(C_ACC, C_TEXT, 80));
  }
  int hx = x+22 + (phase*3)%(w-44);
  tft.fillCircle(hx, baseY, 3, C_MINT);
}

static void showResult(const char* title, const char* line2, uint16_t color, unsigned long ms, Screen backTo){
  drawBackground();
  drawTitle(" ");

  drawCard(24, 60, 272, 164);

  tft.setFont(&FreeSansBold12pt7b);
  tft.setTextColor(color);
  tft.setCursor(56, 120);
  tft.print(title);
  tft.setFont(nullptr);

  tft.setFont(&FreeSans9pt7b);
  tft.setTextColor(C_TEXT);
  tft.setCursor(56, 152);
  tft.print(line2);
  tft.setFont(nullptr);

  resultUntil = millis() + ms;
  returnAfterResult = backTo;
  screen = SCR_RESULT;
}

// ---------------- REMOVE UI (list of cards) ----------------
static Button removeRows[AccessControl::MAX_CARDS];
static char   removeLabels[AccessControl::MAX_CARDS][16]; // "AA BB CC DD"

static void drawRemoveList(){
  drawBackground();
  drawTitle("REMOVE");
  drawBackIcon();

  drawCard(16, 58, 288, 172);

  // header info
  tft.setFont(&FreeSans9pt7b);
  tft.setTextColor(C_SUB);
  tft.setCursor(30, 84);
  tft.print("Tap a card to remove");
  tft.setCursor(230, 84);
  tft.print(accessCtrl.count());
  tft.print("/4");
  tft.setFont(nullptr);

  // rows
  int startY = 96;
  int rowH   = 32;

  uint8_t shown = 0;
  for(uint8_t i=0;i<AccessControl::MAX_CARDS;i++){
    if(!accessCtrl.isUsed(i)) {
      removeRows[i] = {0,0,0,0,""};
      removeLabels[i][0] = 0;
      continue;
    }

    uint8_t uid[4];
    accessCtrl.getUid(i, uid);

    char hex12[12];
    uidToHex(uid, hex12);
    // label: hex12 already spaced; store as button label
    strncpy(removeLabels[i], hex12, sizeof(removeLabels[i]) - 1);
    removeLabels[i][sizeof(removeLabels[i]) - 1] = 0;

    int y = startY + shown * rowH;

    // clickable area
    removeRows[i] = {28, y, 264, 28, removeLabels[i]};

    // draw row "pill"
    uint16_t fill = blend565(C_CARD2, C_BG2, 40);
    tft.fillRoundRect(removeRows[i].x, removeRows[i].y, removeRows[i].w, removeRows[i].h, 12, fill);
    tft.drawRoundRect(removeRows[i].x, removeRows[i].y, removeRows[i].w, removeRows[i].h, 12, blend565(C_STROKE, fill, 120));

    // left: uid
    tft.setFont(&FreeSansBold9pt7b);
    tft.setTextColor(C_TEXT);
    tft.setCursor(removeRows[i].x + 14, removeRows[i].y + 20);
    tft.print(removeLabels[i]);
    tft.setFont(nullptr);

    // right: "X"
    tft.fillCircle(removeRows[i].x + removeRows[i].w - 18, removeRows[i].y + 14, 9, blend565(C_BAD, fill, 120));
    tft.setTextColor(C_BG);
    tft.setFont(&FreeSansBold9pt7b);
    tft.setCursor(removeRows[i].x + removeRows[i].w - 22, removeRows[i].y + 18);
    tft.print("x");
    tft.setFont(nullptr);

    shown++;
  }

  if(accessCtrl.count() == 0){
    tft.setFont(&FreeSans9pt7b);
    tft.setTextColor(C_SUB);
    tft.setCursor(60, 150);
    tft.print("No cards registered");
    tft.setFont(nullptr);
  }
}

// ---------------- RFID read (4-byte only) ----------------
static bool readUid4(uint8_t outUid[4]){
  if(!rfid.PICC_IsNewCardPresent()) return false;
  if(!rfid.PICC_ReadCardSerial()) return false;

  if(rfid.uid.size != 4){
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
    return false;
  }

  for(int i=0;i<4;i++) outUid[i] = rfid.uid.uidByte[i];

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  return true;
}

// ---------------- Secret Admin Area ----------------
static bool inTitleArea(int x,int y){
  return (y >= 0 && y <= 46 && x >= 90 && x <= 230);
}

static void handleSecretAdminTap(int x,int y){
  if(!inTitleArea(x,y)) return;

  unsigned long now = millis();
  if(titleTapCount == 0){
    titleTapWindowStart = now;
    titleTapCount = 1;
    return;
  }

  if(now - titleTapWindowStart > 2000){
    titleTapWindowStart = now;
    titleTapCount = 1;
    return;
  }

  titleTapCount++;
  if(titleTapCount >= 3){
    titleTapCount = 0;
    pinLen = 0; pinBuf[0] = 0;
    screen = SCR_PIN;
    drawPin();
  }
}

// ---------------- Setup / Loop ----------------
void setup(){
  Serial.begin(115200);
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI);

  tft.begin();
  tft.setRotation(3);
  initTheme();

  ts.begin();
  ts.setRotation(3);

  rfid.PCD_Init();

  // ✅ Açılışta direkt SCAN
  screen = SCR_SCAN;
  drawScanLike("Scan your card");
}

static void redrawCurrent(){
  if(screen == SCR_MENU) drawMenu();
  else if(screen == SCR_ADMIN) drawAdmin();
  else if(screen == SCR_LOGS) drawLogs();
  else if(screen == SCR_SCAN) drawScanLike("Scan your card");
  else if(screen == SCR_ADD) drawScanLike("Scan to add card");
  else if(screen == SCR_REMOVE) drawRemoveList();
  else if(screen == SCR_PIN) drawPin();
  else drawScanLike("Scan your card");
}

void loop(){
  if(screen == SCR_RESULT){
    if((long)(millis() - resultUntil) >= 0){
      screen = returnAfterResult;
      redrawCurrent();
    }
    return;
  }

  int x,y;
  if(readTouch(x,y)){
    bool back = (x < 60 && y < 46);

    if(screen == SCR_SCAN){
      if(back){ screen = SCR_MENU; drawMenu(); }
      else handleSecretAdminTap(x,y); // scan ekranındayken de gizli admin olsun istiyorsan kalsın
    }
    else if(screen == SCR_MENU){
      handleSecretAdminTap(x,y);

      if(hit(bScan,x,y)){
        screen = SCR_SCAN;
        drawScanLike("Scan your card");
      } else if(hit(bLogs,x,y)){
        screen = SCR_LOGS;
        drawLogs();
      }
    }
    else if(screen == SCR_LOGS){
      if(back){ screen = SCR_MENU; drawMenu(); }
    }
    else if(screen == SCR_PIN){
      if(back){ screen = SCR_MENU; drawMenu(); }
      else{
        auto pressDigit = [&](char d){
          if(pinLen < 6){
            pinBuf[pinLen++] = d;
            pinBuf[pinLen] = 0;
            drawPinStars();
          }
        };

        if(hit(k1,x,y)) pressDigit('1');
        else if(hit(k2,x,y)) pressDigit('2');
        else if(hit(k3,x,y)) pressDigit('3');
        else if(hit(k4,x,y)) pressDigit('4');
        else if(hit(k5,x,y)) pressDigit('5');
        else if(hit(k6,x,y)) pressDigit('6');
        else if(hit(k7,x,y)) pressDigit('7');
        else if(hit(k8,x,y)) pressDigit('8');
        else if(hit(k9,x,y)) pressDigit('9');
        else if(hit(k0,x,y)) pressDigit('0');
        else if(hit(kDel,x,y)){
          if(pinLen > 0){
            pinBuf[--pinLen] = 0;
            drawPinStars();
          }
        }
        else if(hit(kOk,x,y)){
          if(strcmp(pinBuf, ADMIN_PIN) == 0){
            screen = SCR_ADMIN;
            drawAdmin();
          } else {
            showResult("DENIED", "Wrong PIN", C_BAD, 900, SCR_MENU);
          }
        }
      }
    }
    else if(screen == SCR_ADMIN){
      if(back){ screen = SCR_MENU; drawMenu(); }
      else if(hit(bAdd,x,y)){
        screen = SCR_ADD;
        drawScanLike("Scan to add card");
      }
      else if(hit(bRemove,x,y)){
        screen = SCR_REMOVE;
        drawRemoveList();
      }
    }
    else if(screen == SCR_ADD){
      if(back){ screen = SCR_ADMIN; drawAdmin(); }
    }
    else if(screen == SCR_REMOVE){
      if(back){ screen = SCR_ADMIN; drawAdmin(); }
      else{
        // Tap a listed card to remove
        for(uint8_t i=0;i<AccessControl::MAX_CARDS;i++){
          if(!accessCtrl.isUsed(i)) continue;
          if(removeRows[i].w == 0) continue;
          if(hit(removeRows[i], x, y)){
            uint8_t uid[4];
            accessCtrl.getUid(i, uid);
            char uidText[12]; uidToHex(uid, uidText);

            bool ok = accessCtrl.removeAt(i);
            pushLog(uid, ok);

            Serial.print("REMOVE SLOT "); Serial.print(i);
            Serial.print(" UID "); Serial.println(uidText);

            showResult(ok ? "REMOVED" : "FAILED", uidText, ok ? C_MINT : C_BAD, 1000, SCR_ADMIN);
            break;
          }
        }
      }
    }
  }

  // animation only in scan/add
  if(screen == SCR_SCAN || screen == SCR_ADD) animateScan();

  // RFID logic
  if(screen == SCR_SCAN){
    uint8_t uid[4];
    if(readUid4(uid)){
      char uidText[12]; uidToHex(uid, uidText);
      bool ok = accessCtrl.isAuthorized(uid);
      pushLog(uid, ok);

      Serial.print("UID: "); Serial.print(uidText);
      Serial.println(ok ? " -> GRANTED" : " -> DENIED");

      showResult(ok ? "GRANTED" : "DENIED", uidText, ok ? C_MINT : C_BAD, 1200, SCR_SCAN);
      // scan ekranına geri dönsün (sen istersen SCR_MENU de yaparız)
    }
  }
  else if(screen == SCR_ADD){
    uint8_t uid[4];
    if(readUid4(uid)){
      char uidText[12]; uidToHex(uid, uidText);

      bool added = accessCtrl.addCard(uid);
      pushLog(uid, added);

      Serial.print("ADD UID: "); Serial.print(uidText);
      Serial.println(added ? " -> ADDED" : " -> FAILED");

      showResult(added ? "ADDED" : "FAILED", uidText, added ? C_MINT : C_BAD, 1000, SCR_ADMIN);
    }
  }
}
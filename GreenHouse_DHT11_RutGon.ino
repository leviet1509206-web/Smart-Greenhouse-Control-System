// GreenHouse, Uno R3. LCD SDA=A4, SCL=A5. HC-05 TXD->D8, RXD<-D9 chia áp.
#include <Wire.h>
#include <EEPROM.h>
#include <AltSoftSerial.h>
#include <dhtnew.h>
#include <LiquidCrystal_I2C.h>
#ifndef RELAY_KICH_LOW
#define RELAY_KICH_LOW 1
#endif
const byte CHAN_DHT = 5, CHAN_RELAY = 6, CHAN_DAT = A0;
const byte NUT[] = {2, 3, 4};       // AUTO, MAN ON, MAN OFF
const byte LED[] = {7, 10, 11};    // AUTO, MAN, phun
const byte AUTO = 1, ON = 2, OFF = 3;
const byte DAT_BAT[] = {75, 35}, DAT_TAT[] = {95, 55}; // 0 PAW, 1 TEST
const int AM_BAT = 60, AM_TAT = 65, NONG_BAT = 30, NONG_TAT = 28;
const int DHT_AM_TOI_DA = 90;
const unsigned long CHU_KY_DHT = 2100, HAN_DHT = 6000;
const byte RELAY_BAT = RELAY_KICH_LOW ? LOW : HIGH;
const byte RELAY_TAT = RELAY_KICH_LOW ? HIGH : LOW;
AltSoftSerial bt;
DHTNEW dht(CHAN_DHT);
LiquidCrystal_I2C lcd(0x27, 16, 2);
bool cheDoAuto = false, dangPhun = false;
bool canDat = false, canAm = false, canMat = false;
int trangThaiDaIn[] = {-1, -1, -1, -1, -1};
byte lenhCho = 0, nguonLenh = 0;    // 0 USB, 1 HC-05, 2 nút
bool nutCu[] = {HIGH, HIGH, HIGH}, nutOn[] = {HIGH, HIGH, HIGH};
unsigned long doiNut[3], lanDat, lanDht, lanDhtTot, lanBaoCao;
int mauDat[16], tongDat, adcMoi, adcDat, phanTramDat = -1;
byte viTriMau, soMau, mauLoi;
bool datTot, dhtDaDoc, coSoDht;
byte loiDht;
float nhietDo, doAm;
bool dungTest, batBt, daHieuChuan, canBaoCao = true;
int moc[2], mocTam[] = {-1, -1};
char lenh[2][40];                    // Đệm riêng cho USB và HC-05
byte daiLenh[2];
bool lenhLoi[2];
unsigned long lucNhan[2];
byte diaChiLcd, viTriBt;
unsigned int soBanTin;
unsigned long lanLcd, lanTimLcd, lanGuiBt;
char lcdCu[2][17], banTin[184];     // Đệm chung cho Serial và HC-05
// AUTO giữ từng yêu cầu giữa hai ngưỡng và phun khi có ít nhất một yêu cầu.
bool dhtTot() {
  return coSoDht && loiDht < 2 && millis() - lanDhtTot <= HAN_DHT;
}
const char *tenCheDo() {
  return cheDoAuto ? "AUTO" : "MANUAL";
}
const char *batTat(bool bat) {
  return bat ? "ON" : "OFF";
}
const char *tenProfile() {
  return dungTest ? "TEST" : "PAW";
}
void nhanLenh(byte giaTri, byte nguon) {
  if (giaTri < lenhCho) return;
  lenhCho = giaTri;
  nguonLenh = nguon;
}
void baoThayDoi() {
  const bool trangThai[] = {cheDoAuto, dangPhun, canDat, canAm, canMat};
  const __FlashStringHelper *nhan[] = {F("CHE DO: "), F("PHUN SUONG: "),
    F("YEU CAU TU DAT: "), F("YEU CAU TANG AM: "), F("YEU CAU GIAM NHIET: ")};
  for (byte i = 0; i < 5; i++) {
    if (trangThaiDaIn[i] == trangThai[i]) continue;
    Serial.print(nhan[i]);
    if (i == 0) Serial.println(tenCheDo());
    else if (i == 1) Serial.println(batTat(dangPhun));
    else Serial.println(trangThai[i]);
    trangThaiDaIn[i] = trangThai[i];
    canBaoCao = true;
  }
}
void dieuKhien() {
  if (lenhCho == AUTO) cheDoAuto = true;
  else if (lenhCho == ON || lenhCho == OFF) {
    cheDoAuto = false;
    dangPhun = lenhCho == ON;
    canDat = canAm = canMat = false;
  }
  if (cheDoAuto) {
    const bool khiTot = dhtTot();
    if (phanTramDat < 0 || phanTramDat >= DAT_TAT[dungTest]) canDat = false;
    else if (phanTramDat <= DAT_BAT[dungTest]) canDat = true;
    if (!khiTot || doAm >= AM_TAT) canAm = false;
    else if (doAm < AM_BAT) canAm = true;
    if (!khiTot || nhietDo <= NONG_TAT) canMat = false;
    else if (nhietDo >= NONG_BAT) canMat = true;
    dangPhun = canDat || canAm || canMat;
  }
  digitalWrite(CHAN_RELAY, dangPhun ? RELAY_BAT : RELAY_TAT);
  digitalWrite(LED[0], cheDoAuto);
  digitalWrite(LED[1], !cheDoAuto);
  digitalWrite(LED[2], dangPhun);
  if (lenhCho) {
    const char *giaTri = lenhCho == AUTO ? "AUTO" : batTat(lenhCho == ON);
    const char *nguon[] = {"USB", "HC05", "BUTTON"};
    Serial.print(F("ACCEPT src="));
    Serial.print(nguon[nguonLenh]);
    Serial.print(F(" value="));
    Serial.println(giaTri);
    if (nguonLenh == 1) {
      bt.print(F("ACK:"));
      bt.println(giaTri);
    }
    lenhCho = 0;
    canBaoCao = true;
  }
  baoThayDoi();
}
void docNut() {
  for (byte i = 0; i < 3; i++) {
    bool giaTri = digitalRead(NUT[i]);
    if (giaTri != nutCu[i]) {
      nutCu[i] = giaTri;
      doiNut[i] = millis();
    }
    if (giaTri == nutOn[i] || millis() - doiNut[i] < 35) continue;
    nutOn[i] = giaTri;
    if (giaTri == LOW) nhanLenh(i + 1, 2);
  }
}
bool adcHopLe(int adc) {
  return adc >= 3 && adc <= 1020;
}
void tinhDat() {
  phanTramDat = -1;
  if (!daHieuChuan || !datTot) return;
  long khoang = dungTest ? 10000 : 2500;
  long giaTri = (adcDat - (long)moc[0]) * khoang / (moc[1] - moc[0]);
  if (!dungTest) giaTri += 7500;
  phanTramDat = (constrain(giaTri, 0L, 10000L) + 50) / 100;
}
void docDat() {
  if (millis() - lanDat < 50) return;
  lanDat = millis();
  adcMoi = analogRead(CHAN_DAT);
  if (adcHopLe(adcMoi)) mauLoi = 0;
  else if (mauLoi < 4) mauLoi++;
  tongDat += adcMoi - mauDat[viTriMau];
  mauDat[viTriMau] = adcMoi;
  viTriMau = (viTriMau + 1) % 16;
  if (soMau < 16) soMau++;
  adcDat = tongDat / soMau;
  bool datTruoc = datTot;
  datTot = soMau == 16 && adcHopLe(adcDat) && mauLoi < 4;
  tinhDat();
  if (datTruoc == datTot) return;
  Serial.println(datTot ? F("SENSOR SOIL_ADC=OK") : F("ERROR SOIL_ADC_RAIL"));
  canBaoCao = true;
}
bool dangNhanLenh() {
  return daiLenh[0] || daiLenh[1] || lenhLoi[0] || lenhLoi[1] ||
    Serial.available() || (batBt && bt.available());
}
void docDht() {
  if (millis() - lanDht < CHU_KY_DHT || dangNhanLenh()) return;
  Serial.flush();
  if (batBt) bt.flush();
  if (dangNhanLenh()) return;
  lanDht = millis();
  pinMode(CHAN_DHT, INPUT_PULLUP);
  int ma = DHTLIB_ERROR_SENSOR_NOT_READY;
  if (digitalRead(CHAN_DHT) == HIGH) ma = dht.read();
  pinMode(CHAN_DHT, INPUT_PULLUP);
  if (ma == DHTLIB_WAITING_FOR_READ) return;
  float t = dht.getTemperature(), h = dht.getHumidity();
  bool hopLe = ma == DHTLIB_OK && t >= 0 && t <= 50 &&
    h >= 20 && h <= DHT_AM_TOI_DA;
  dhtDaDoc = true;
  if (hopLe) {
    nhietDo = t;
    doAm = h;
    lanDhtTot = millis();
    coSoDht = true;
    loiDht = 0;
  } else if (loiDht < 2) loiDht++;
  Serial.print(hopLe ? F("SENSOR DHT11=OK code=") : F("ERROR DHT11 code="));
  Serial.print(ma);
  if (ma == DHTLIB_OK) {
    if (!hopLe) Serial.print(F(" OUT_OF_DHT11_RANGE"));
    Serial.print(F(" RAW_T_C="));
    Serial.print(t, 1);
    Serial.print(F(" RAW_RH_PCT="));
    Serial.print(h, 1);
  }
  Serial.println();
  canBaoCao = true;
}
// Đọc các bản ghi EEPROM đã lưu từ bản trước.
bool mocHopLe(int dau, int cuoi) {
  return adcHopLe(dau) && adcHopLe(cuoi) && abs(dau - cuoi) >= 12;
}
unsigned int crc(const byte *b) {
  unsigned int ketQua = 0xFFFF;
  for (byte i = 0; i < 8; i++) {
    ketQua ^= (unsigned int)b[i] << 8;
    for (byte j = 0; j < 8; j++) {
      if (ketQua & 0x8000) ketQua = (ketQua << 1) ^ 0x1021;
      else ketQua <<= 1;
    }
  }
  return ketQua;
}
void napMoc() {
  byte b[10];
  EEPROM.get(dungTest ? 16 : 0, b);
  moc[0] = word(b[5], b[4]);
  moc[1] = word(b[7], b[6]);
  daHieuChuan = b[0] == (dungTest ? 'T' : 'I') &&
    b[1] == (dungTest ? 'S' : 'R') && b[2] == (dungTest ? 1 : 4) &&
    b[3] == 0 && mocHopLe(moc[0], moc[1]) && crc(b) == word(b[9], b[8]);
  if (!daHieuChuan) moc[0] = moc[1] = 0;
  tinhDat();
}
bool luuMoc() {
  byte b[10] = {(byte)(dungTest ? 'T' : 'I'), (byte)(dungTest ? 'S' : 'R'),
    (byte)(dungTest ? 1 : 4), 0, lowByte(mocTam[0]), highByte(mocTam[0]),
    lowByte(mocTam[1]), highByte(mocTam[1]), 0, 0};
  unsigned int kiemTra = crc(b);
  b[8] = lowByte(kiemTra);
  b[9] = highByte(kiemTra);
  int viTri = dungTest ? 16 : 0;
  byte nhan = b[0];
  b[0] = 0;
  EEPROM.put(viTri, b);
  EEPROM.update(viTri, nhan);
  napMoc();
  return daHieuChuan && moc[0] == mocTam[0] && moc[1] == mocTam[1];
}
void luuCaiDat() {
  byte giaTri = dungTest + 2 * batBt;
  byte b[] = {0, 'P', giaTri, (byte)~giaTri};
  EEPROM.put(48, b);
  EEPROM.update(48, 'G');
}
void napCaiDat() {
  byte b[4];
  EEPROM.get(48, b);
  if (b[0] != 'G' || b[1] != 'P' || b[2] > 3 || b[3] != (byte)~b[2])
    b[2] = 0;
  dungTest = b[2] & 1;
  batBt = b[2] & 2;
}
void xemMoc() {
  Serial.print(F("CAL profile="));
  Serial.print(tenProfile());
  Serial.print(F(" active="));
  Serial.print(daHieuChuan ? F("YES") : F("NO"));
  const __FlashStringHelper *nhan[] = {F(" first="), F(" full="),
    F(" stagedFirst="), F(" stagedFull=")};
  const int giaTri[] = {moc[0], moc[1], mocTam[0], mocTam[1]};
  for (byte i = 0; i < 4; i++) {
    Serial.print(nhan[i]);
    if (giaTri[i] < 0) Serial.print('-');
    else Serial.print(giaTri[i]);
  }
  Serial.println();
}
void baoLoi(const __FlashStringHelper *chu, byte kenh) {
  Serial.print(F("ERROR: "));
  Serial.println(chu);
  if (kenh == 1 && batBt) {
    bt.print(F("ERR:"));
    bt.println(chu);
  }
}
void lenhCaiDat(const char *chu, byte kenh) {
  if (kenh == 1) return baoLoi(F("USB_ONLY"), kenh);
  if (!strcmp(chu, "CAL SHOW")) return xemMoc();
  if (cheDoAuto || dangPhun || lenhCho) return baoLoi(F("SEND_OFF_FIRST"), 0);
  if (!strcmp(chu, "PROFILE TEST") || !strcmp(chu, "PROFILE PAW")) {
    dungTest = !strcmp(chu, "PROFILE TEST");
    mocTam[0] = mocTam[1] = -1;
    luuCaiDat();
    napMoc();
    Serial.print(F("PROFILE="));
    Serial.println(tenProfile());
  } else if (!strcmp(chu, "BT ON") || !strcmp(chu, "BT OFF")) {
    bool bat = !strcmp(chu, "BT ON");
    if (bat != batBt) {
      if (bat) bt.begin(9600);
      else bt.end();
      batBt = bat;
      daiLenh[1] = viTriBt = 0;
      lenhLoi[1] = false;
      banTin[0] = 0;
    }
    luuCaiDat();
    Serial.print(F("BT="));
    Serial.println(batTat(batBt));
  } else if (!strcmp(chu, "CAL CLEAR") || !strcmp(chu, "CAL CANCEL")) {
    mocTam[0] = mocTam[1] = -1;
    if (!strcmp(chu, "CAL CLEAR")) {
      EEPROM.update(dungTest ? 16 : 0, 0);
      napMoc();
      Serial.println(F("CAL erased; remains MANUAL OFF"));
    } else Serial.println(F("CAL staged values cancelled"));
  } else if (!strcmp(chu, "CAL SAVE")) {
    if (mocTam[0] < 0 || mocTam[1] < 0) return baoLoi(F("CAPTURE_BOTH"), 0);
    if (!mocHopLe(mocTam[0], mocTam[1])) return baoLoi(F("CAL_SPAN_TOO_SMALL"), 0);
    if (!luuMoc()) return baoLoi(F("EEPROM_VERIFY"), 0);
    mocTam[0] = mocTam[1] = -1;
    Serial.println(F("CAL SAVED; remains MANUAL OFF"));
  } else {
    bool dau = !strcmp(chu, "CAL AIR") || !strcmp(chu, "CAL START");
    bool cuoi = !strcmp(chu, "CAL WATER") || !strcmp(chu, "CAL FULL");
    bool mocTest = !strcmp(chu, "CAL AIR") || !strcmp(chu, "CAL WATER");
    if (!dau && !cuoi) return baoLoi(F("UNKNOWN_SETTING"), 0);
    if (mocTest != dungTest) return baoLoi(F("WRONG_PROFILE"), 0);
    if (!datTot || mauLoi) return baoLoi(F("SOIL_NOT_READY"), 0);
    mocTam[dau ? 0 : 1] = adcDat;
    xemMoc();
  }
  canBaoCao = true;
}
void xuLyLenh(const char *chu, byte kenh) {
  if (!strcmp(chu, "AUTO")) nhanLenh(AUTO, kenh);
  else if (!strcmp(chu, "ON")) nhanLenh(ON, kenh);
  else if (!strcmp(chu, "OFF")) nhanLenh(OFF, kenh);
  else if (!strcmp(chu, "STATUS") || !strcmp(chu, "RAW") || !strcmp(chu, "?"))
    canBaoCao = true;
  else if (!strncmp(chu, "CAL", 3) || !strncmp(chu, "PROFILE ", 8) ||
           !strncmp(chu, "BT ", 3)) lenhCaiDat(chu, kenh);
  else if (!strcmp(chu, "HELP")) {
    if (kenh == 1) bt.println(F("AUTO;ON;OFF;STATUS;"));
    else Serial.println(F("AUTO; ON; OFF; STATUS; RAW;\r\n"
      "MAN OFF: BT ON|OFF; PROFILE TEST|PAW; CAL SHOW|CANCEL|CLEAR;\r\n"
      "TEST: CAL AIR; CAL WATER; CAL SAVE;\r\n"
      "PAW: CAL START; CAL FULL; CAL SAVE;"));
  } else baoLoi(F("UNKNOWN_CMD"), kenh);
}
void docLenh(Stream &cong, byte kenh) {
  if ((daiLenh[kenh] || lenhLoi[kenh]) && millis() - lucNhan[kenh] > 5000) {
    daiLenh[kenh] = 0;
    lenhLoi[kenh] = false;
    baoLoi(F("CMD_TIMEOUT"), kenh);
  }
  if (!cong.available()) return;
  unsigned long lucByte = micros();
  for (byte i = 0; i < 64; ) {
    if (!cong.available()) {
      if (micros() - lucByte >= 2000) break;
      continue;
    }
    i++;
    lucByte = micros();
    lucNhan[kenh] = millis();
    char c = cong.read();
    if (c == ';' || c == '\n' || c == '\r') {
      byte dai = daiLenh[kenh];
      if (dai && lenh[kenh][dai - 1] == ' ') dai--;
      lenh[kenh][dai] = 0;
      if (lenhLoi[kenh]) baoLoi(F("BAD_OR_LONG_CMD"), kenh);
      else if (dai) xuLyLenh(lenh[kenh], kenh);
      daiLenh[kenh] = 0;
      lenhLoi[kenh] = false;
    } else if (!lenhLoi[kenh]) {
      byte dai = daiLenh[kenh];
      if (c == '\t') c = ' ';
      if (c == ' ' && (!dai || lenh[kenh][dai - 1] == ' ')) continue;
      if (c < 32 || c > 126 || dai == 39) lenhLoi[kenh] = true;
      else {
        lenh[kenh][dai] = toupper(c);
        daiLenh[kenh]++;
      }
    }
  }
}
void docDieuKhien() {
  docLenh(Serial, 0);
  if (batBt) docLenh(bt, 1);
  docNut();
}
bool timLcd(byte diaChi) {
  Wire.clearWireTimeoutFlag();
  Wire.beginTransmission(diaChi);
  return Wire.endTransmission() == 0 && !Wire.getWireTimeoutFlag();
}
void ghiLcd(byte dong, char *chu) {
  byte dai = strlen(chu);
  memset(chu + dai, ' ', 16 - dai);
  chu[16] = 0;
  if (!strcmp(lcdCu[dong], chu)) return;
  lcd.setCursor(0, dong);
  lcd.print(chu);
  strcpy(lcdCu[dong], chu);
}
void chuSoDat(char *chu) {
  if (phanTramDat < 0) strcpy(chu, "NA");
  else itoa(phanTramDat, chu, 10);
}
void hienThiLcd() {
  if (!diaChiLcd) {
    if (millis() - lanTimLcd < 5000) return;
    lanTimLcd = millis();
    byte diaChi = 0x27;
    if (!timLcd(diaChi)) {
      diaChi = 0x3F;
      if (!timLcd(diaChi)) return;
    }
    lcd = LiquidCrystal_I2C(diaChi, 16, 2);
    lcd.init();
    Wire.setWireTimeout(5000, true);
    lcd.backlight();
    if (Wire.getWireTimeoutFlag()) return;
    diaChiLcd = diaChi;
    memset(lcdCu, 0, sizeof(lcdCu));
    Serial.print(F("LCD I2C=0x"));
    Serial.print(diaChiLcd, HEX);
    Serial.println(F(" BACKLIGHT_CMD=ON"));
  }
  if (millis() - lanLcd < 500) return;
  lanLcd = millis();
  if (!timLcd(diaChiLcd)) {
    diaChiLcd = 0;
    return;
  }
  char dong[17], t[7], h[7], dat[5];
  if (dhtTot()) {
    snprintf(dong, sizeof(dong), "%sC RH:%s%%",
      dtostrf(nhietDo, 0, 1, t), dtostrf(doAm, 0, 1, h));
  } else strcpy(dong, dhtDaDoc ? "DHT11: ERROR" : "DHT11: WAIT");
  ghiLcd(0, dong);
  if (soMau == 16 && !datTot) strcpy(dat, "ERR");
  else if (phanTramDat < 0) strcpy(dat, "--%");
  else snprintf(dat, sizeof(dat), "%u%%", (unsigned int)phanTramDat);
  snprintf(dong, sizeof(dong), "S:%s %s %s", dat,
    cheDoAuto ? "AUTO" : "MAN", batTat(dangPhun));
  ghiLcd(1, dong);
  if (Wire.getWireTimeoutFlag()) diaChiLcd = 0;
}
const char *lyDo() {
  if (!cheDoAuto) return dangPhun ? PSTR("MANUAL_ON") : PSTR("MANUAL_OFF");
  if (dangPhun) return PSTR("AUTO_DEMAND");
  if (!daHieuChuan) return PSTR("CALIBRATION_REQUIRED");
  if (soMau < 16 || !dhtDaDoc) return PSTR("BOOT_WAIT_SENSOR");
  if (!datTot) return PSTR("SOIL_ADC_FAULT");
  if (!dhtTot()) return PSTR("DHT_FAULT");
  return PSTR("ALL_SATISFIED");
}
const char *trangThaiDht(bool tot) {
  if (tot) return loiDht ? "HOLD" : "OK";
  return dhtDaDoc ? "ERROR" : "WAIT";
}
// Dùng chung số đo cho bản tin Serial và HC-05. Ưu tiên xử lý lệnh mới.
void baoCao() {
  if (!canBaoCao) return;
  canBaoCao = false;
  char t[7] = "NA", h[7] = "NA", dat[5];
  const char nhuCau[] = {canDat ? 'S' : '-', canAm ? 'A' : '-',
    canMat ? 'T' : '-', 0};
  bool tot = dhtTot();
  if (tot) {
    dtostrf(nhietDo, 0, 1, t);
    dtostrf(doAm, 0, 1, h);
  }
  chuSoDat(dat);
  const char *cal = daHieuChuan ? "OK" : "NEEDED";
  const char *nhanDat = dungTest ? "SOIL_TEST" : "PAW_EST";
  const char *tinhTrangDht = trangThaiDht(tot);
  const char *lyDoPhun = lyDo();
  snprintf_P(banTin, sizeof(banTin), PSTR(
    "DATA T=%sC RH=%s%% %s=%s%% ADC=%d RAW=%d MODE=%s WATER=%s CAL=%s"
    " DHT=%s SOIL_OK=%d PROFILE=%s BT=%s SOIL_THR=%d/%d NEEDS=%s WHY=%S"),
    t, h, nhanDat, dat, adcDat, adcMoi, tenCheDo(), batTat(dangPhun), cal,
    tinhTrangDht, datTot, tenProfile(), batTat(batBt), DAT_BAT[dungTest],
    DAT_TAT[dungTest], nhuCau, lyDoPhun);
  Serial.print('[');
  Serial.print(millis());
  Serial.print(F(" ms] "));
  Serial.println(banTin);
  if (!batBt) return;
  soBanTin++;
  snprintf_P(banTin, sizeof(banTin), PSTR(
    "BEGIN:%u\r\nMODE:%s\r\nWATER:%s\r\nT:%sC\r\nRH:%s%%\r\n%s:%s%%\r\n"
    "DHT:%s\r\nCAL:%s\r\nNEEDS:%s\r\nSOIL_OK:%d\r\nWHY:%S\r\n"
    "PROFILE:%s\r\nEND:%u\r\n"), soBanTin, tenCheDo(), batTat(dangPhun),
    t, h, nhanDat, dat, tinhTrangDht, cal, nhuCau, datTot, lyDoPhun,
    tenProfile(), soBanTin);
  viTriBt = 0;
}
void guiBluetooth() {
  if (!batBt || !banTin[viTriBt] || millis() - lanGuiBt < 100 ||
      bt.available() || daiLenh[1]) return;
  lanGuiBt = millis();
  while (banTin[viTriBt]) {
    char c = banTin[viTriBt++];
    bt.write(c);
    if (c == '\n') break;
  }
}
void setup() {
  digitalWrite(CHAN_RELAY, RELAY_TAT);
  pinMode(CHAN_RELAY, OUTPUT);
  for (byte i = 0; i < 3; i++) {
    pinMode(NUT[i], INPUT_PULLUP);
    pinMode(LED[i], OUTPUT);
  }
  Serial.begin(115200);
  napCaiDat();
  napMoc();
  if (batBt) bt.begin(9600);
  dht.setType(11);
  dht.setDisableIRQ(false);
  dht.setWaitForReading(false);
  dht.setReadDelay(2000);
  pinMode(CHAN_DHT, INPUT_PULLUP);
  Wire.begin();
  Wire.setWireTimeout(5000, true);
  lanTimLcd = millis() - 5000UL;
  lanDht = lanBaoCao = millis();
  Serial.println(F("GREENHOUSE DHT11 - BAN RUT GON"));
  dieuKhien();
  xemMoc();
}
void loop() {
  docDieuKhien();
  docDat();
  dieuKhien();
  docDht();
  docDieuKhien();
  dieuKhien();
  if (millis() - lanBaoCao >= CHU_KY_DHT) {
    lanBaoCao = millis();
    canBaoCao = true;
  }
  baoCao();
  guiBluetooth();
  hienThiLcd();
}

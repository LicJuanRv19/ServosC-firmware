// =====================================================
//  ServosC · firmware para Arduino Uno / Nano
//  4 servomotores controlados por Bluetooth (HC-05 / HC-06)
// =====================================================
//
//  Bluetooth por SoftwareSerial: RX = D10, TX = D11, 9600 baudios.
//
//  Comandos (una línea terminada en '\n'):
//    S1:90 ... S4:90     mueve un servo (0-180 grados)
//    A:90                mueve los 4 servos al mismo ángulo
//    P:3,5,6,9           cambia los pines de S1..S4 (admite A0..A5)
//                        y los guarda en la EEPROM
//
//  Los comandos también se aceptan por el cable USB (9600 baudios).
//
//  Los pines de abajo son los que se usan si la EEPROM no tiene
//  pines guardados. La app ServosC los cambia sin volver a subir
//  el código.

#include <Servo.h>
#include <SoftwareSerial.h>
#include <EEPROM.h>

// Bluetooth: RX, TX
SoftwareSerial bluetooth(10, 11);

// Crear los 4 servomotores
Servo servos[4];

// Pines de señal
byte pinesServo[4] = {3, 5, 6, 9};

// Posiciones iniciales
int posiciones[4] = {90, 90, 90, 90};

String comando = "";     // línea que llega por Bluetooth
String comandoUsb = "";  // línea que llega por el cable USB

// Marca que indica que la EEPROM tiene pines guardados
const byte EEPROM_MARCA = 0x5C;

// D0/D1: USB. D10/D11: Bluetooth. A6/A7 del Nano: solo entradas.
bool pinValido(int pin) {
  return pin >= 2 && pin <= 19 && pin != 10 && pin != 11;
}

bool pinesValidos(const byte pines[4]) {
  for (int i = 0; i < 4; i++) {
    if (!pinValido(pines[i])) return false;
    for (int j = 0; j < i; j++) {
      if (pines[i] == pines[j]) return false;
    }
  }
  return true;
}

void cargarPines() {
  if (EEPROM.read(0) != EEPROM_MARCA) return;
  byte leidos[4];
  for (int i = 0; i < 4; i++) leidos[i] = EEPROM.read(1 + i);
  if (!pinesValidos(leidos)) return;
  for (int i = 0; i < 4; i++) pinesServo[i] = leidos[i];
}

void guardarPines() {
  EEPROM.update(0, EEPROM_MARCA);
  for (int i = 0; i < 4; i++) EEPROM.update(1 + i, pinesServo[i]);
}

void conectarServos() {
  for (int i = 0; i < 4; i++) {
    servos[i].attach(pinesServo[i]);
    servos[i].write(posiciones[i]);
  }
}

// "A0".."A5" o un número
int leerPin(String texto) {
  texto.trim();
  if (texto.length() == 0) return -1;
  if (texto.charAt(0) == 'A') return 14 + texto.substring(1).toInt();
  return texto.toInt();
}

void setup() {
  Serial.begin(9600);
  bluetooth.begin(9600);

  cargarPines();
  conectarServos();

  Serial.println("ServosC listo");
  bluetooth.println("ServosC listo");
}

void loop() {

  while (bluetooth.available()) {
    char caracter = bluetooth.read();

    if (caracter == '\n') {
      procesarComando(comando, bluetooth, false);
      comando = "";
    }
    else if (caracter != '\r' && comando.length() < 20) {
      comando += caracter;
    }
  }

  // Los mismos comandos por USB: la app envía los pines
  // por el cable justo después de subir el código.
  while (Serial.available()) {
    char caracter = Serial.read();

    if (caracter == '\n') {
      procesarComando(comandoUsb, Serial, true);
      comandoUsb = "";
    }
    else if (caracter != '\r' && comandoUsb.length() < 20) {
      comandoUsb += caracter;
    }
  }
}

void procesarComando(String cmd, Stream &salida, bool porUsb) {

  cmd.trim();
  cmd.toUpperCase();

  // Mover los cuatro servos al mismo ángulo
  if (cmd.startsWith("A:")) {

    int angulo = cmd.substring(2).toInt();

    if (angulo >= 0 && angulo <= 180) {
      for (int i = 0; i < 4; i++) {
        posiciones[i] = angulo;
        servos[i].write(angulo);
      }

      Serial.println("Todos los servos: " + String(angulo));
    }

    return;
  }

  // Cambiar los pines: P:3,5,6,9
  if (cmd.startsWith("P:")) {

    byte nuevos[4];
    String resto = cmd.substring(2);

    for (int i = 0; i < 4; i++) {
      int coma = resto.indexOf(',');
      if (i < 3 && coma < 0) return;
      String parte = (i < 3) ? resto.substring(0, coma) : resto;
      int pin = leerPin(parte);
      if (pin < 0 || pin > 255) return;
      nuevos[i] = pin;
      if (i < 3) resto = resto.substring(coma + 1);
    }

    if (!pinesValidos(nuevos)) {
      salida.println("Pines no validos");
      return;
    }

    bool iguales = true;
    for (int i = 0; i < 4; i++) {
      if (nuevos[i] != pinesServo[i]) iguales = false;
    }
    if (iguales) {
      if (porUsb) salida.println("Pines OK");
      return;
    }

    for (int i = 0; i < 4; i++) servos[i].detach();
    for (int i = 0; i < 4; i++) pinesServo[i] = nuevos[i];
    guardarPines();
    conectarServos();

    salida.println(porUsb ? "Pines OK" : "Pines actualizados");
    return;
  }

  // Control individual: S1:90, S2:45, etc.
  if (cmd.length() >= 4 && cmd.charAt(0) == 'S'
      && cmd.charAt(2) == ':') {

    int numeroServo = cmd.charAt(1) - '1';
    int angulo = cmd.substring(3).toInt();

    if (numeroServo >= 0 && numeroServo < 4 &&
        angulo >= 0 && angulo <= 180) {

      posiciones[numeroServo] = angulo;
      servos[numeroServo].write(angulo);

      Serial.print("Servo ");
      Serial.print(numeroServo + 1);
      Serial.print(": ");
      Serial.println(angulo);
    }
  }
}

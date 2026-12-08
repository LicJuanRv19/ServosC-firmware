#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include "driver/gpio.h"

// =====================================================
//  ServosC · ROBO ARM CONTROLLER
//  ESP32 / ESP32-S3
//  4 SERVOMOTORES
//  CONTROL DESDE LA APP SERVOSC O DESDE LA PAGINA WEB
//
//  Peticiones HTTP (http://192.168.4.1):
//    /status                     estado y pines actuales
//    /move?a=90&b=90&c=90&d=90   mueve los 4 servos (0-180)
//    /pins?a=4&b=5&c=6&d=7       cambia los GPIO de S1..S4
//                                y los guarda en la memoria NVS
//    /wifi?ssid=Garra2&pass=clave123
//                                cambia el nombre y la clave de
//                                la red (se aplica al reiniciar)
// =====================================================


// =====================================================
//  1. CONFIGURACION WIFI
// =====================================================

// Red por defecto. Si la app ServosC le dio a la placa un nombre
// y una clave propios (para usar varios ESP32 a la vez sin que
// choquen sus redes), esos se guardan en la memoria NVS y tienen
// prioridad sobre estos dos valores.
const char* WIFI_SSID = "GarraRobotica";
const char* WIFI_PASSWORD = "garra1234";

// Red en uso (la de la NVS o la de arriba)
String redNombre = WIFI_SSID;
String redClave = WIFI_PASSWORD;

WebServer server(80);


// =====================================================
//  2. CONFIGURACION DE SERVOMOTORES
// =====================================================

// GPIO utilizados si no hay pines guardados en la memoria NVS.
// La app ServosC los cambia sin volver a subir el codigo.
uint8_t SERVO_PINS[4] = {
  4, 5, 6, 7
};

// Pines conectados en este momento (para soltarlos al cambiar)
int pinesActivos[4] = {
  -1, -1, -1, -1
};

// Posiciones iniciales
int servoAngles[4] = {
  90, 90, 90, 90
};

// Limites iniciales de los pulsos PWM.
// Se recomienda mantenerlos conservadores durante
// las primeras pruebas para evitar forzar la mecanica.

const int SERVO_MIN_US = 1000;
const int SERVO_MAX_US = 2000;


// =====================================================
//  2b. SEÑAL DE LOS SERVOS CON EL PWM DEL ESP32 (LEDC)
//  Sin librerías externas: funciona con el core
//  esp32 2.x y 3.x, en ESP32 y en ESP32-S3.
// =====================================================

const int SERVO_HZ = 50;     // periodo de 20 ms
const int SERVO_BITS = 14;   // resolución: 0..16383

uint32_t dutyDesdeUs(int us) {

  return (uint32_t) us * ((1UL << SERVO_BITS) - 1) / 20000UL;

}

bool servoConectar(int id, int pin) {

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  return ledcAttach(pin, SERVO_HZ, SERVO_BITS);
#else
  ledcSetup(id, SERVO_HZ, SERVO_BITS);
  ledcAttachPin(pin, id);
  return true;
#endif

}

void servoSoltar(int id, int pin) {

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcDetach(pin);
#else
  ledcDetachPin(pin);
#endif

}

void servoEscribir(int id, int angulo) {

  if (pinesActivos[id] < 0) return;

  int us = map(angulo, 0, 180, SERVO_MIN_US, SERVO_MAX_US);

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(pinesActivos[id], dutyDesdeUs(us));
#else
  ledcWrite(id, dutyDesdeUs(us));
#endif

}


// =====================================================
//  3. PAGINA WEB COMPLETA
// =====================================================

const char INDEX_HTML[] PROGMEM = R"rawliteral(

<!DOCTYPE html>
<html lang="es">

<head>

<meta charset="UTF-8">

<meta name="viewport"
content="width=device-width,
initial-scale=1,
maximum-scale=1,
user-scalable=no,
viewport-fit=cover">

<meta name="theme-color" content="#0b1019">

<title>ROBO ARM Controller</title>

<style>

/* =================================================
   ESTILO GENERAL
================================================= */

:root {

  --bg: #0b1019;
  --panel: #151f2e;
  --panel2: #1d2a3d;
  --line: #304158;

  --mint: #71f0c1;
  --blue: #69aaff;
  --red: #ff8295;
  --purple: #c6a0ff;

  --white: #edf5ff;
  --muted: #8294ac;

}

* {

  box-sizing: border-box;

  -webkit-tap-highlight-color: transparent;

}

html, body {

  margin: 0;

  width: 100%;
  height: 100%;

  overflow: hidden;

  background: var(--bg);

  color: var(--white);

  font-family: Inter, system-ui, Arial, sans-serif;

  user-select: none;
  -webkit-user-select: none;

  overscroll-behavior: none;

}

button {

  font: inherit;

  color: inherit;

  border: 0;

  cursor: pointer;

  touch-action: manipulation;

}


/* =================================================
   CONTENEDOR PRINCIPAL
================================================= */

.app {

  height: 100vh;
  height: 100dvh;

  width: 100%;

  padding:

    max(10px, env(safe-area-inset-top))

    max(14px, env(safe-area-inset-right))

    max(10px, env(safe-area-inset-bottom))

    max(14px, env(safe-area-inset-left));

  display: grid;

  grid-template-columns:

    minmax(0, 1fr)

    minmax(190px, 0.85fr)

    minmax(0, 1fr);

  gap: clamp(10px, 2vw, 26px);

  align-items: center;

  background:

    radial-gradient(
      ellipse at 50% 50%,
      #19283b 0%,
      #0b1019 68%
    );

}


/* =================================================
   LATERALES
================================================= */

.side {

  height: 100%;

  display: flex;

  flex-direction: column;

  justify-content: center;

  align-items: center;

  gap: 12px;

  min-width: 0;

}

.side-title {

  text-align: center;

  font-size: clamp(10px, 1.6vw, 15px);

  font-weight: 800;

  letter-spacing: 2px;

}

.side-subtitle {

  color: var(--muted);

  font-size: 10px;

  letter-spacing: 1px;

  margin-top: 4px;

  text-align: center;

}


/* =================================================
   JOYSTICKS
================================================= */

.stick {

  position: relative;

  width: clamp(120px, 32vh, 205px);

  aspect-ratio: 1;

  border-radius: 50%;

  touch-action: none;

  flex-shrink: 0;

  background:

    radial-gradient(
      circle,
      #263951 0%,
      #18283d 60%,
      #101a29 100%
    );

  border: 2px solid #3a506d;

  box-shadow:

    inset 0 0 24px #0008,

    0 12px 35px #0008;

}

.stick::before {

  content: "";

  position: absolute;

  inset: 13%;

  border-radius: 50%;

  border: 1px dashed #61758f66;

}

.stick::after {

  content: "";

  position: absolute;

  width: 4px;

  height: 4px;

  left: 50%;

  top: 50%;

  transform: translate(-50%, -50%);

  background: var(--mint);

  border-radius: 50%;

  box-shadow: 0 0 12px var(--mint);

}

.direction {

  position: absolute;

  color: #879bb5;

  font-size: 12px;

  font-weight: bold;

  pointer-events: none;

}

.direction.up {

  top: 5%;

  left: 50%;

  transform: translateX(-50%);

}

.direction.down {

  bottom: 5%;

  left: 50%;

  transform: translateX(-50%);

}

.direction.left {

  left: 5%;

  top: 50%;

  transform: translateY(-50%);

}

.direction.right {

  right: 5%;

  top: 50%;

  transform: translateY(-50%);

}


/* PIEZA CENTRAL DEL JOYSTICK */

.knob {

  position: absolute;

  width: 43%;

  height: 43%;

  left: 50%;

  top: 50%;

  transform: translate(-50%, -50%);

  border-radius: 50%;

  background:

    radial-gradient(
      circle at 35% 28%,
      #647994 0%,
      #344963 45%,
      #18283b 100%
    );

  border: 2px solid #8298b4;

  box-shadow:

    0 7px 17px #0009,

    inset 0 2px 5px #ffffff35;

  pointer-events: none;

  display: flex;

  align-items: center;

  justify-content: center;

}

.knob span {

  font-size: clamp(23px, 5vh, 36px);

  color: #dceafa;

  opacity: .8;

}

.stick-hint {

  color: #9bacc1;

  font-size: 10px;

  text-align: center;

  letter-spacing: 1px;

}


/* =================================================
   PANEL CENTRAL
================================================= */

.center {

  width: 100%;

  min-width: 0;

  max-width: 320px;

  justify-self: center;

  background:

    linear-gradient(
      145deg,
      #19273a,
      #111a28
    );

  border: 1px solid #34465d;

  border-radius: 22px;

  padding: clamp(12px, 2.3vh, 22px);

  box-shadow: 0 15px 45px #0007;

}


/* =================================================
   LOGOTIPO
================================================= */

.brand {

  display: flex;

  justify-content: center;

  align-items: center;

  gap: 9px;

}

.brand-icon {

  width: 38px;

  height: 38px;

  background: #71f0c11b;

  color: var(--mint);

  border: 1px solid #71f0c144;

  border-radius: 12px;

  display: grid;

  place-items: center;

  font-size: 21px;

}

.brand h1 {

  font-size: clamp(16px, 2.5vw, 22px);

  letter-spacing: 2px;

  margin: 0;

}

.brand p {

  margin: 3px 0 0;

  font-size: 9px;

  color: var(--muted);

  letter-spacing: 2px;

}


/* =================================================
   CONEXION WIFI
================================================= */

.connection {

  display: flex;

  justify-content: center;

  align-items: center;

  gap: 7px;

  margin: 13px 0;

  font-size: 10px;

  color: var(--mint);

  letter-spacing: 1px;

}

.dot {

  width: 8px;

  height: 8px;

  background: var(--mint);

  border-radius: 50%;

  box-shadow: 0 0 9px var(--mint);

}


/* =================================================
   INDICADORES DE LOS SERVOS
================================================= */

.readings {

  display: grid;

  grid-template-columns: repeat(4, 1fr);

  gap: 5px;

  margin-bottom: 13px;

}

.reading {

  background: #0d1725;

  border: 1px solid #2d4058;

  border-radius: 9px;

  text-align: center;

  padding: 8px 2px;

}

.reading small {

  display: block;

  color: var(--muted);

  font-size: 9px;

  margin-bottom: 5px;

}

.reading strong {

  font-size: clamp(12px, 2vw, 17px);

  color: var(--mint);

}


/* =================================================
   BOTONES
================================================= */

.action-label {

  text-align: center;

  color: var(--muted);

  font-size: 9px;

  letter-spacing: 1.5px;

  margin: 5px 0 8px;

}

.actions {

  display: grid;

  grid-template-columns: 1fr 1fr;

  gap: 7px;

}

.action {

  min-height: 39px;

  border-radius: 10px;

  background: #263951;

  border: 1px solid #405873;

  font-size: 10px;

  font-weight: 800;

  letter-spacing: .5px;

  transition:

    transform .1s,

    filter .1s;

}

.action:active {

  transform: scale(.95);

  filter: brightness(1.3);

}

.action.home {

  background: #244f49;

  border-color: #397f70;

  color: #a5ffdf;

}

.action.open {

  background: #233d60;

  border-color: #426fa6;

  color: #a9ceff;

}

.action.close {

  background: #593040;

  border-color: #87445d;

  color: #ffb4c8;

}

.action.full {

  grid-column: 1 / -1;

  background: #202d40;

}

.help {

  text-align: center;

  margin-top: 12px;

  color: #778aa4;

  font-size: 9px;

}


/* =================================================
   AVISO DE POSICION VERTICAL
================================================= */

.rotate {

  display: none;

  position: fixed;

  inset: 0;

  z-index: 20;

  background: #0b1019;

  align-items: center;

  justify-content: center;

  text-align: center;

  padding: 25px;

}

.rotate-icon {

  font-size: 54px;

  color: var(--mint);

  display: block;

  margin-bottom: 15px;

}

.rotate h2 {

  font-size: 22px;

}

.rotate p {

  color: var(--muted);

  font-size: 14px;

}


/* =================================================
   RESPONSIVE
================================================= */

@media (orientation: portrait) {

  .app {

    display: none;

  }

  .rotate {

    display: flex;

  }

}


@media (orientation: landscape) and (max-height: 380px) {

  .app {

    gap: 8px;

    padding: 6px 10px;

  }

  .stick {

    width: clamp(105px, 30vh, 150px);

  }

  .center {

    padding: 8px;

  }

  .connection {

    margin: 6px 0;

  }

  .reading {

    padding: 5px 1px;

  }

  .action {

    min-height: 31px;

  }

  .help {

    margin-top: 5px;

  }

}

</style>

</head>


<body>


<!-- AVISO PARA GIRAR EL CELULAR -->

<div class="rotate">

  <div>

    <span class="rotate-icon">↻</span>

    <h2>Gira tu celular</h2>

    <p>
      Coloca el dispositivo en posición horizontal
      para utilizar el mando robótico.
    </p>

  </div>

</div>



<main class="app">


<!-- =========================================
     JOYSTICK IZQUIERDO
========================================== -->

<section class="side">

  <div>

    <div class="side-title">
      MOVIMIENTO PRINCIPAL
    </div>

    <div class="side-subtitle">
      BASE Y BRAZO
    </div>

  </div>


  <div class="stick" id="stickLeft">

    <span class="direction up">▲</span>

    <span class="direction down">▼</span>

    <span class="direction left">◀</span>

    <span class="direction right">▶</span>

    <div class="knob">

      <span>✥</span>

    </div>

  </div>


  <div class="stick-hint">

    MANTEN Y DESLIZA EL DEDO

  </div>

</section>



<!-- =========================================
     PANEL CENTRAL
========================================== -->

<section class="center">


  <div class="brand">

    <div class="brand-icon">
      ✥
    </div>

    <div>

      <h1>ROBO ARM</h1>

      <p>ROBOTIC CONTROL SYSTEM</p>

    </div>

  </div>



  <!-- ESTADO WIFI -->

  <div class="connection" id="connection">

    <span class="dot"></span>

    <span id="statusText">
      CONECTANDO...
    </span>

  </div>



  <!-- POSICIONES DE LOS SERVOS -->

  <div class="readings">


    <div class="reading">

      <small>BASE</small>

      <strong id="v0">90°</strong>

    </div>


    <div class="reading">

      <small>BRAZO</small>

      <strong id="v1">90°</strong>

    </div>


    <div class="reading">

      <small>ANTEBRAZO</small>

      <strong id="v2">90°</strong>

    </div>


    <div class="reading">

      <small>GARRA</small>

      <strong id="v3">90°</strong>

    </div>


  </div>



  <div class="action-label">

    ACCIONES RAPIDAS

  </div>



  <!-- BOTONES -->

  <div class="actions">


    <button
      class="action home"
      onclick="home()">

      △ INICIO

    </button>


    <button
      class="action full"
      onclick="fullscreen()">

      ⛶ PANTALLA COMPLETA

    </button>


    <button
      class="action open"
      onclick="clawOpen()">

      ○ ABRIR GARRA

    </button>


    <button
      class="action close"
      onclick="clawClose()">

      × CERRAR GARRA

    </button>


  </div>



  <div class="help">

    CONTROL MANUAL · ESP32 · WI-FI

  </div>


</section>



<!-- =========================================
     JOYSTICK DERECHO
========================================== -->

<section class="side">


  <div>

    <div class="side-title">
      MOVIMIENTO SECUNDARIO
    </div>

    <div class="side-subtitle">
      ANTEBRAZO Y GARRA
    </div>

  </div>



  <div class="stick" id="stickRight">

    <span class="direction up">▲</span>

    <span class="direction down">▼</span>

    <span class="direction left">◀</span>

    <span class="direction right">▶</span>

    <div class="knob">

      <span>✥</span>

    </div>

  </div>



  <div class="stick-hint">

    MANTEN Y DESLIZA EL DEDO

  </div>


</section>


</main>



<script>


// ==========================================
// CONFIGURACION GENERAL
// ==========================================

// Angulos iniciales de los servos

let angles = [90, 90, 90, 90];


// Ultimos angulos enviados al ESP32

let lastSent = [90, 90, 90, 90];


// Cambiar a -1 si un servo se mueve al contrario

const servoDirection = [1, 1, 1, 1];


// Velocidad de movimiento en grados por segundo

const SPEED = 85;


// Limites de movimiento

const MIN_ANGLE = 0;

const MAX_ANGLE = 180;


// Apertura y cierre inicial de la garra
// Ajustar estos angulos a la mecanica real.

const CLAW_OPEN_ANGLE = 45;

const CLAW_CLOSE_ANGLE = 135;


// ==========================================
// VARIABLES DE LOS JOYSTICKS
// ==========================================

let leftStick = {
  x: 0,
  y: 0
};

let rightStick = {
  x: 0,
  y: 0
};


// ==========================================
// VARIABLES DE COMUNICACION
// ==========================================

let lastTime = performance.now();

let lastSend = 0;

let requestInFlight = false;


// ==========================================
// CONFIGURACION DE JOYSTICKS
// ==========================================

function bindStick(elementId, state) {


  const element = document.getElementById(elementId);

  const knob = element.querySelector(".knob");


  let active = false;

  let pointerId = null;



  // CALCULAR POSICION DEL DEDO

  function update(event) {


    const rect = element.getBoundingClientRect();


    const centerX = rect.left + rect.width / 2;

    const centerY = rect.top + rect.height / 2;


    const maxDistance = rect.width * 0.32;


    let x = (event.clientX - centerX) / maxDistance;

    let y = (event.clientY - centerY) / maxDistance;


    const distance = Math.sqrt(x*x + y*y);


    // Limitar el movimiento a un circulo

    if (distance > 1) {

      x /= distance;

      y /= distance;

    }


    state.x = x;

    state.y = y;


    // Movimiento visual del joystick

    knob.style.left = (50 + x * 32) + "%";

    knob.style.top = (50 + y * 32) + "%";


  }



  // PRESIONAR JOYSTICK

  element.addEventListener("pointerdown", event => {


    event.preventDefault();


    active = true;

    pointerId = event.pointerId;


    element.setPointerCapture(pointerId);


    update(event);


  });



  // MOVER JOYSTICK

  element.addEventListener("pointermove", event => {


    if (!active || event.pointerId !== pointerId) {

      return;

    }


    event.preventDefault();


    update(event);


  });



  // SOLTAR JOYSTICK

  function release(event) {


    if (!active || event.pointerId !== pointerId) {

      return;

    }


    active = false;

    pointerId = null;


    // Detener el movimiento.
    // El servo conserva su posicion actual.

    state.x = 0;

    state.y = 0;


    knob.style.left = "50%";

    knob.style.top = "50%";


  }



  element.addEventListener("pointerup", release);

  element.addEventListener("pointercancel", release);


  element.addEventListener("lostpointercapture", () => {


    active = false;

    pointerId = null;


    state.x = 0;

    state.y = 0;


    knob.style.left = "50%";

    knob.style.top = "50%";


  });


  element.addEventListener("contextmenu", event => {

    event.preventDefault();

  });


}


// Activar los dos joysticks

bindStick("stickLeft", leftStick);

bindStick("stickRight", rightStick);


// ==========================================
// DETENER MOVIMIENTO DE JOYSTICKS
// ==========================================

function stopAllSticks() {


  leftStick.x = 0;

  leftStick.y = 0;


  rightStick.x = 0;

  rightStick.y = 0;


  document.querySelectorAll(".knob").forEach(knob => {

    knob.style.left = "50%";

    knob.style.top = "50%";

  });


}


window.addEventListener("blur", stopAllSticks);


document.addEventListener("visibilitychange", () => {

  if (document.hidden) {

    stopAllSticks();

  }

});


// ==========================================
// ACTUALIZAR INDICADORES
// ==========================================

function updateReadings() {


  for (let i = 0; i < 4; i++) {


    document.getElementById("v" + i).textContent =

      Math.round(angles[i]) + "°";


  }


}


// ==========================================
// ENVIAR POSICIONES AL ESP32
// ==========================================

async function sendPositions() {


  if (requestInFlight) {

    return;

  }


  // Redondear posiciones

  const sent = angles.map(value => Math.round(value));


  // Comprobar si existe algun cambio

  const changed = sent.some((value, i) => {

    return value !== lastSent[i];

  });


  if (!changed) {

    return;

  }


  requestInFlight = true;


  // Preparar los cuatro angulos

  const query = new URLSearchParams({

    a: sent[0],

    b: sent[1],

    c: sent[2],

    d: sent[3]

  });


  const controller = new AbortController();


  const timeout = setTimeout(() => {

    controller.abort();

  }, 1200);


  try {


    const response = await fetch(

      "/move?" + query.toString(),

      {

        cache: "no-store",

        signal: controller.signal

      }

    );


    if (!response.ok) {

      throw new Error("Error de comunicacion");

    }


    lastSent = sent.slice();


    setConnection(true);


  } catch (error) {


    setConnection(false);


  } finally {


    clearTimeout(timeout);

    requestInFlight = false;


  }


}


// ==========================================
// INDICADOR DE CONEXION
// ==========================================

function setConnection(connected) {


  const status = document.getElementById("statusText");

  const indicator = document.querySelector(".dot");


  if (connected) {


    status.textContent = "ESP32 CONECTADO";

    status.style.color = "#71f0c1";


    indicator.style.background = "#71f0c1";

    indicator.style.boxShadow = "0 0 9px #71f0c1";


  } else {


    status.textContent = "SIN COMUNICACION";

    status.style.color = "#ff8295";


    indicator.style.background = "#ff8295";

    indicator.style.boxShadow = "0 0 9px #ff8295";


  }


}


// ==========================================
// COMPROBAR CONEXION
// ==========================================

async function checkConnection() {


  try {


    const response = await fetch(

      "/status",

      {

        cache: "no-store"

      }

    );


    if (!response.ok) {

      throw new Error("ESP32 desconectado");

    }


    setConnection(true);


  } catch (error) {


    setConnection(false);


  }


}


// Comprobar conexion cada 2 segundos

checkConnection();

setInterval(checkConnection, 2000);


// ==========================================
// CONTROL DE MOVIMIENTO
// ==========================================

function controlLoop(now) {


  // Calcular tiempo transcurrido

  let dt = Math.min(

    (now - lastTime) / 1000,

    0.05

  );


  lastTime = now;


  // Asignar los movimientos a los servos

  const commands = [

    leftStick.x,

    -leftStick.y,

    rightStick.x,

    -rightStick.y

  ];


  // Actualizar los cuatro angulos

  for (let i = 0; i < 4; i++) {


    let power = commands[i];


    // Zona muerta para evitar movimientos involuntarios

    if (Math.abs(power) < 0.10) {

      power = 0;

    }


    // Aplicar velocidad y direccion

    angles[i] +=

      power *

      SPEED *

      dt *

      servoDirection[i];


    // Limitar el recorrido

    angles[i] = Math.max(

      MIN_ANGLE,

      Math.min(MAX_ANGLE, angles[i])

    );


  }


  // Actualizar indicadores

  updateReadings();


  // Enviar datos cada 100 milisegundos

  if (now - lastSend >= 100) {


    lastSend = now;


    sendPositions();


  }


  // Continuar el bucle

  requestAnimationFrame(controlLoop);


}


// Iniciar control

requestAnimationFrame(controlLoop);


// ==========================================
// BOTON INICIO
// ==========================================

function home() {


  // Detener los joysticks

  stopAllSticks();


  // Colocar todos los servos a 90 grados

  angles = [90, 90, 90, 90];


  updateReadings();


  // Enviar inmediatamente

  sendPositions();


}


// ==========================================
// ABRIR GARRA
// ==========================================

function clawOpen() {


  angles[3] = CLAW_OPEN_ANGLE;


  updateReadings();


  sendPositions();


}


// ==========================================
// CERRAR GARRA
// ==========================================

function clawClose() {


  angles[3] = CLAW_CLOSE_ANGLE;


  updateReadings();


  sendPositions();


}


// ==========================================
// PANTALLA COMPLETA Y HORIZONTAL
// ==========================================

async function fullscreen() {


  // Solicitar pantalla completa

  try {


    if (!document.fullscreenElement) {


      await document.documentElement.requestFullscreen();


    }


  } catch (error) {


    console.log("Pantalla completa no disponible");


  }


  // Solicitar orientacion horizontal

  try {


    if (

      screen.orientation &&

      screen.orientation.lock

    ) {


      await screen.orientation.lock("landscape");


    }


  } catch (error) {


    console.log("Bloqueo horizontal no disponible");

  }


}


</script>


</body>

</html>

)rawliteral";


// =====================================================
//  4. FUNCION PARA MOVER UN SERVO
// =====================================================

void moverServo(int id, int angulo) {

  if (id < 0 || id >= 4) {

    return;

  }

  angulo = constrain(angulo, 0, 180);

  servoAngles[id] = angulo;

  servoEscribir(id, angulo);

}


// =====================================================
//  4b. PINES CONFIGURABLES (MEMORIA NVS)
// =====================================================

Preferences memoria;

bool pinValido(int pin) {

  return pin >= 0 && pin < GPIO_NUM_MAX &&
         GPIO_IS_VALID_OUTPUT_GPIO((gpio_num_t) pin);

}

bool pinesValidos(const uint8_t pines[4]) {

  for (int i = 0; i < 4; i++) {

    if (!pinValido(pines[i])) return false;

    for (int j = 0; j < i; j++) {

      if (pines[i] == pines[j]) return false;

    }

  }

  return true;

}

void cargarPines() {

  uint8_t leidos[4];

  if (memoria.getBytesLength("pines") != 4) return;

  memoria.getBytes("pines", leidos, 4);

  if (!pinesValidos(leidos)) return;

  for (int i = 0; i < 4; i++) SERVO_PINS[i] = leidos[i];

}

void conectarServos() {

  for (int i = 0; i < 4; i++) {

    if (pinesActivos[i] >= 0) {

      servoSoltar(i, pinesActivos[i]);

      pinesActivos[i] = -1;

    }

  }

  for (int i = 0; i < 4; i++) {

    if (!servoConectar(i, SERVO_PINS[i])) {

      Serial.print("Error al conectar servo ");
      Serial.println(i + 1);

    } else {

      pinesActivos[i] = SERVO_PINS[i];

      servoEscribir(i, servoAngles[i]);

      Serial.print("Servo ");
      Serial.print(i + 1);
      Serial.print(" conectado en GPIO ");
      Serial.println(SERVO_PINS[i]);

    }

  }

}

String pinesJson() {

  String json = "[";

  for (int i = 0; i < 4; i++) {

    if (i > 0) json += ",";
    json += String(SERVO_PINS[i]);

  }

  return json + "]";

}

// Valida, guarda en la NVS y aplica los pines nuevos.
bool aplicarPines(const uint8_t nuevos[4]) {

  if (!pinesValidos(nuevos)) return false;

  bool iguales = true;

  for (int i = 0; i < 4; i++) {

    if (nuevos[i] != SERVO_PINS[i]) iguales = false;

  }

  if (!iguales) {

    for (int i = 0; i < 4; i++) SERVO_PINS[i] = nuevos[i];

    memoria.putBytes("pines", SERVO_PINS, 4);

    conectarServos();

  }

  return true;

}


// =====================================================
//  4b2. NOMBRE Y CLAVE DE LA RED WIFI (MEMORIA NVS)
// =====================================================

// Nombre: 1-32 caracteres. Clave: 8-63 caracteres (WPA2).
bool redValida(const String &nombre, const String &clave) {

  if (nombre.length() < 1 || nombre.length() > 32) return false;

  if (clave.length() < 8 || clave.length() > 63) return false;

  for (unsigned int i = 0; i < nombre.length(); i++) {

    if ((uint8_t) nombre[i] < 32) return false;

  }

  for (unsigned int i = 0; i < clave.length(); i++) {

    if (clave[i] < 32 || clave[i] > 126) return false;

  }

  return true;

}

void cargarRed() {

  redNombre = WIFI_SSID;
  redClave = WIFI_PASSWORD;

  String nombre = memoria.getString("ssid", "");
  String clave = memoria.getString("clave", "");

  if (redValida(nombre, clave)) {

    redNombre = nombre;
    redClave = clave;

  }

}

// Guarda la red nueva. Nombre vacio = volver a la red por defecto.
bool guardarRed(const String &nombre, const String &clave) {

  if (nombre.length() == 0) {

    memoria.remove("ssid");
    memoria.remove("clave");

    return true;

  }

  if (!redValida(nombre, clave)) return false;

  memoria.putString("ssid", nombre);
  memoria.putString("clave", clave);

  return true;

}

String textoJson(const String &texto) {

  String json = "\"";

  for (unsigned int i = 0; i < texto.length(); i++) {

    char c = texto[i];

    if (c == '"' || c == '\\') json += '\\';

    json += c;

  }

  return json + "\"";

}

// Se pone en true al cambiar la red: el loop reinicia la placa.
bool reiniciarPendiente = false;


// =====================================================
//  4c. COMANDOS POR EL CABLE USB
//  La app envia "P:4,5,6,7" justo despues de subir el
//  codigo, para que la placa quede con tus pines, y
//  "W:nombre<TAB>clave" con la red WiFi elegida
//  ("W:" solo = red por defecto).
// =====================================================

String lineaUsb = "";

void procesarLineaUsb(Stream &puerto, String linea) {

  // La red distingue mayusculas: se procesa antes de convertir.
  if (linea.startsWith("W:") || linea.startsWith("w:")) {

    String resto = linea.substring(2);
    int tab = resto.indexOf('\t');
    String nombre = tab < 0 ? resto : resto.substring(0, tab);
    String clave = tab < 0 ? "" : resto.substring(tab + 1);

    if (!guardarRed(nombre, clave)) {

      puerto.println("Red no valida");
      return;

    }

    puerto.println("WiFi OK");

    // Si la red cambio, reinicia para crearla con el nombre nuevo.
    String antes = redNombre + "\t" + redClave;
    cargarRed();

    if (antes != redNombre + "\t" + redClave) reiniciarPendiente = true;

    return;

  }

  linea.trim();
  linea.toUpperCase();

  if (!linea.startsWith("P:")) return;

  uint8_t nuevos[4];
  String resto = linea.substring(2);

  for (int i = 0; i < 4; i++) {

    int coma = resto.indexOf(',');

    if (i < 3 && coma < 0) {

      puerto.println("Pines no validos");
      return;

    }

    String parte = (i < 3) ? resto.substring(0, coma) : resto;
    int pin = parte.toInt();

    if (pin < 0 || pin > 255) {

      puerto.println("Pines no validos");
      return;

    }

    nuevos[i] = pin;

    if (i < 3) resto = resto.substring(coma + 1);

  }

  puerto.println(aplicarPines(nuevos) ? "Pines OK" : "Pines no validos");

}

void leerUsb(Stream &puerto) {

  while (puerto.available()) {

    char c = puerto.read();

    if (c == '\n') {

      procesarLineaUsb(puerto, lineaUsb);
      lineaUsb = "";

    } else if (c != '\r' && lineaUsb.length() < 120) {

      lineaUsb += c;

    }

  }

}


// =====================================================
//  5. CONFIGURACION DEL SERVIDOR WEB
// =====================================================

void configurarServidor() {


  // PAGINA PRINCIPAL

  server.on("/", HTTP_GET, []() {


    server.sendHeader("Cache-Control", "no-store");


    server.send_P(

      200,

      "text/html; charset=utf-8",

      INDEX_HTML

    );


  });



  // ESTADO DEL ESP32

  server.on("/status", HTTP_GET, []() {


    server.sendHeader("Cache-Control", "no-store");


    server.send(

      200,

      "application/json",

      "{\"connected\":true,\"pins\":" + pinesJson() +
      ",\"ssid\":" + textoJson(redNombre) + "}"

    );


  });



  // CONTROL DE LOS CUATRO SERVOS

  server.on("/move", HTTP_GET, []() {


    const char* keys[4] = {

      "a", "b", "c", "d"

    };


    int valores[4];


    // Comprobar que llegaron los cuatro valores

    for (int i = 0; i < 4; i++) {


      if (!server.hasArg(keys[i])) {


        server.send(

          400,

          "text/plain",

          "Faltan parametros"

        );


        return;

      }


      String valor = server.arg(keys[i]);


      // Rechazar valores vacios

      if (valor.length() == 0) {


        server.send(

          400,

          "text/plain",

          "Valor vacio"

        );


        return;

      }


      // Aceptar solamente numeros

      for (unsigned int j = 0; j < valor.length(); j++) {


        if (!isDigit(valor[j])) {


          server.send(

            400,

            "text/plain",

            "Valor incorrecto"

          );


          return;

        }


      }


      valores[i] = valor.toInt();


      // Comprobar limites

      if (valores[i] < 0 || valores[i] > 180) {


        server.send(

          400,

          "text/plain",

          "Angulo fuera de rango"

        );


        return;

      }


    }


    // Actualizar los cuatro servos

    for (int i = 0; i < 4; i++) {


      moverServo(i, valores[i]);


    }


    server.send(

      200,

      "text/plain",

      "OK"

    );


  });



  // CAMBIAR LOS PINES DE LOS SERVOS

  server.on("/pins", HTTP_GET, []() {

    const char* keys[4] = { "a", "b", "c", "d" };

    uint8_t nuevos[4];

    for (int i = 0; i < 4; i++) {

      if (!server.hasArg(keys[i])) {

        server.send(400, "text/plain", "Faltan parametros");
        return;

      }

      int pin = server.arg(keys[i]).toInt();

      if (pin < 0 || pin > 255) {

        server.send(400, "text/plain", "Pin incorrecto");
        return;

      }

      nuevos[i] = pin;

    }

    if (!aplicarPines(nuevos)) {

      server.send(400, "text/plain", "Pines no validos");
      return;

    }

    server.send(200, "application/json", pinesJson());

  });



  // CAMBIAR EL NOMBRE Y LA CLAVE DE LA RED WIFI
  // (sin ssid = volver a la red por defecto)

  server.on("/wifi", HTTP_GET, []() {

    String nombre = server.hasArg("ssid") ? server.arg("ssid") : "";
    String clave = server.hasArg("pass") ? server.arg("pass") : "";

    if (!guardarRed(nombre, clave)) {

      server.send(400, "text/plain", "Red no valida");
      return;

    }

    server.send(200, "text/plain", "WiFi OK. Reiniciando...");

    reiniciarPendiente = true;

  });



  // PAGINAS NO ENCONTRADAS

  server.onNotFound([]() {


    server.send(

      404,

      "text/plain",

      "Pagina no encontrada"

    );


  });



  // INICIAR SERVIDOR

  server.begin();


  Serial.println("Servidor web iniciado");

}


// =====================================================
//  6. CONFIGURACION INICIAL
// =====================================================

void setup() {


  Serial.begin(115200);

#if ARDUINO_USB_CDC_ON_BOOT
  Serial0.begin(115200);
#endif


  delay(500);


  Serial.println();

  Serial.println("================================");

  Serial.println("     ROBO ARM CONTROLLER");

  Serial.println("     ServosC · ESP32");

  Serial.println("================================");


  // ---------------------------------------------------
  // INICIAR SERVOMOTORES
  // ---------------------------------------------------

  Serial.println("Iniciando servomotores...");

  memoria.begin("servosc", false);

  cargarPines();

  conectarServos();

  cargarRed();


  // ---------------------------------------------------
  // CREAR RED WIFI
  // ---------------------------------------------------

  Serial.println();

  Serial.println("Iniciando punto de acceso WiFi...");


  WiFi.mode(WIFI_AP);


  WiFi.setSleep(false);


  bool wifiOK = WiFi.softAP(

    redNombre.c_str(),

    redClave.c_str()

  );


  if (wifiOK) {


    Serial.println();

    Serial.println("WIFI INICIADO CORRECTAMENTE");


    Serial.print("Red: ");

    Serial.println(redNombre);


    Serial.print("Contrasena: ");

    Serial.println(redClave);


    Serial.print("Direccion IP: ");

    Serial.println(WiFi.softAPIP());


  } else {


    Serial.println("ERROR AL INICIAR WIFI");

  }


  // ---------------------------------------------------
  // INICIAR SERVIDOR WEB
  // ---------------------------------------------------

  configurarServidor();


  Serial.println();

  Serial.println("================================");

  Serial.println("      SISTEMA LISTO");

  Serial.println("================================");

  Serial.println("Conecta tu celular al WiFi:");

  Serial.println(redNombre);

  Serial.println();

  Serial.println("Abre en Chrome:");

  Serial.println("http://192.168.4.1");

  Serial.println("================================");


}


// =====================================================
//  7. BUCLE PRINCIPAL
// =====================================================

void loop() {


  server.handleClient();


  // Comandos por el cable USB. Con "USB CDC On Boot" activado
  // (ESP32-S3), Serial es el USB nativo y Serial0 el puerto UART.
  leerUsb(Serial);

#if ARDUINO_USB_CDC_ON_BOOT
  leerUsb(Serial0);
#endif


  // Red WiFi cambiada: reinicia para crearla con el nombre nuevo
  // (con margen para que salga la respuesta).
  if (reiniciarPendiente) {

    delay(300);

    ESP.restart();

  }


  delay(1);


}

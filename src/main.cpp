// Arranque y paro de un motor a traves de las entradas digitales de un Agronic 2000.
// El ESP32 solo simula contactos: la logica de arranque y la proteccion son del Agronic.
// Ordenes por el puerto serie: 'a' arranca, 'p' para, 'e' muestra el estado.
//
// Starts and stops an engine through the digital inputs of an Agronic 2000 controller.
// The ESP32 only simulates contacts: starting logic and protection stay in the Agronic.
// Serial commands: 'a' starts, 'p' stops, 'e' shows the state.
#include <Arduino.h>
#include <esp_task_wdt.h>

// Salidas hacia los optoacopladores. Mejor evitar GPIO14 para el arranque: puede dar pulsos al encender el ESP32:
// Outputs to the optocouplers. Better avoid GPIO14 for starting: it may pulse while the ESP32 boots:
static const uint8_t PIN_ARRANQUE = 25;
static const uint8_t PIN_PARO = 27;

// Lectura del presostato, activa a nivel bajo:
// Oil pressure switch reading, active low:
static const uint8_t PIN_PRESOSTATO = 26;

// El Agronic mira la entrada IP al cambiar de minuto: el pulso debe durar mas de 60 s:
// The Agronic checks the IP input when the minute changes: the pulse must last more than 60 s:
static const uint32_t T_PULSO_ARRANQUE = 70000;

// La entrada AT se detecta enseguida. Debe durar mas que su retraso de deteccion:
// The AT input is detected at once. It must last longer than its detection delay:
static const uint32_t T_PULSO_PARO = 5000;

// Tiempo que debe mantenerse estable la lectura del presostato:
// Time the pressure switch reading must stay stable:
static const uint32_t T_FILTRO = 500;

// Tiempo maximo para ver el efecto de cada orden en el presostato:
// Maximum time to see the effect of each order on the pressure switch:
static const uint32_t T_VERIFICAR_ARRANQUE = 240000;
static const uint32_t T_VERIFICAR_PARO = 60000;

static const uint32_t T_WATCHDOG_MS = 10000;

enum Verificacion { NINGUNA, ARRANQUE, PARO, PARO_REPETIDO };

int8_t pinPulso = -1;
uint32_t tPulso = 0;
uint32_t duracionPulso = 0;

bool enMarcha = false;
int ultimaLectura = HIGH;
uint32_t tLectura = 0;

Verificacion verificacion = NINGUNA;
uint32_t tVerificacion = 0;

// Cierra un contacto durante un tiempo, sin bloquear. Nunca hay dos cerrados a la vez:
// Closes a contact for a while, without blocking. Never two closed at once:
void iniciarPulso (uint8_t pin, uint32_t duracion) {
  digitalWrite(PIN_ARRANQUE, LOW);
  digitalWrite(PIN_PARO, LOW);
  digitalWrite(pin, HIGH);
  pinPulso = pin;
  tPulso = millis();
  duracionPulso = duracion;
}

void gestionPulso () {
  if (pinPulso == -1 || millis() - tPulso < duracionPulso) {
    return;
  }
  digitalWrite(pinPulso, LOW);
  pinPulso = -1;
}

void ordenarArranque () {
  if (enMarcha || pinPulso != -1) {
    Serial.println("Arranque ignorado: motor en marcha u orden en curso / Start ignored: engine running or order in progress");
    return;
  }
  iniciarPulso(PIN_ARRANQUE, T_PULSO_ARRANQUE);
  verificacion = ARRANQUE;
  tVerificacion = millis();
  Serial.println("Orden de arranque / Start order");
}

// El paro tiene prioridad y corta un pulso de arranque en curso:
// Stop has priority and cuts a start pulse in progress:
void ordenarParo (Verificacion siguiente) {
  iniciarPulso(PIN_PARO, T_PULSO_PARO);
  verificacion = siguiente;
  tVerificacion = millis();
  Serial.println("Orden de paro / Stop order");
}

void leerPresostato () {
  int lectura = digitalRead(PIN_PRESOSTATO);
  if (lectura != ultimaLectura) {
    ultimaLectura = lectura;
    tLectura = millis();
    return;
  }
  if (millis() - tLectura < T_FILTRO) {
    return;
  }

  bool nuevo = lectura == LOW;
  if (nuevo != enMarcha) {
    enMarcha = nuevo;
    Serial.println(enMarcha ? "Motor EN MARCHA / Engine RUNNING" : "Motor PARADO / Engine STOPPED");
  }
}

// Comprueba con el presostato que el motor obedece. El paro se repite una vez, el arranque no:
// los reintentos de arranque son cosa del Agronic:
// Checks with the pressure switch that the engine obeys. Stop is repeated once, start is not:
// start retries are up to the Agronic:
void gestionVerificacion () {
  if (verificacion == NINGUNA) {
    return;
  }

  bool esArranque = verificacion == ARRANQUE;
  if (enMarcha == esArranque) {
    Serial.println("Orden confirmada por el presostato / Order confirmed by the pressure switch");
    verificacion = NINGUNA;
    return;
  }

  uint32_t plazo = esArranque ? T_VERIFICAR_ARRANQUE : T_VERIFICAR_PARO;
  if (millis() - tVerificacion < plazo) {
    return;
  }

  if (verificacion == PARO) {
    ordenarParo(PARO_REPETIDO);
    return;
  }
  Serial.println(esArranque ? "AVISO: el motor no arranca / WARNING: engine does not start" : "AVISO: el motor no para / WARNING: engine does not stop");
  verificacion = NINGUNA;
}

void setup () {
  // Contactos abiertos antes que nada:
  // Contacts open before anything else:
  pinMode(PIN_ARRANQUE, OUTPUT);
  pinMode(PIN_PARO, OUTPUT);
  digitalWrite(PIN_ARRANQUE, LOW);
  digitalWrite(PIN_PARO, LOW);
  pinMode(PIN_PRESOSTATO, INPUT_PULLUP);
  Serial.begin(115200);

  // Si el programa se cuelga, reinicia y los contactos vuelven a abrirse:
  // If the program hangs, it reboots and the contacts open again:
  esp_task_wdt_config_t watchdog = {
    .timeout_ms = T_WATCHDOG_MS,
    .idle_core_mask = 0,
    .trigger_panic = true,
  };
  esp_task_wdt_reconfigure(&watchdog);
  esp_task_wdt_add(NULL);
  Serial.println("Listo: a = arrancar, p = parar, e = estado / Ready: a = start, p = stop, e = state");
}

void loop () {
  esp_task_wdt_reset();
  leerPresostato();
  gestionPulso();
  gestionVerificacion();

  switch (Serial.read()) {
    case 'a':
      ordenarArranque();
      break;
    case 'p':
      ordenarParo(PARO);
      break;
    case 'e':
      Serial.println(enMarcha ? "Motor en marcha / Engine running" : "Motor parado / Engine stopped");
      break;
  }
}

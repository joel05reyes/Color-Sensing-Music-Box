// Caja musical con sensor de color (ESP32 DevKit V1 + TCS3200).
//
// Modo color:      cada color de la cinta dispara una secuencia de tres notas.
// Modo automático: reproduce una melodía guardada.
// El selector elige la salida: bocina, silencio (centro) o flyback.
//
// Requiere el paquete esp32 de Espressif 3.x (API ledcAttachChannel).

// Sensor de color TCS3200
const int PIN_S0 = 14;
const int PIN_S1 = 27;
const int PIN_S2 = 16;
const int PIN_S3 = 4;
const int PIN_SENSOR = 17;

// Salidas de sonido
const int PIN_BOCINA = 33;
const int PIN_FLYBACK = 32;

// Entradas. La placa tiene resistencias de 10 kΩ a tierra y los contactos
// conectan a 3,3 V, así que todas se activan en alto.
const int PIN_MODO = 25;
const int PIN_SEL_BOCINA = 34;
const int PIN_SEL_FLYBACK = 19;

// Canales LEDC separados para que cada salida tenga su propio temporizador
const int CANAL_BOCINA = 0;
const int CANAL_FLYBACK = 2;
const int BITS_PWM = 10;
const int CICLO_FLYBACK = 300;  // de 1023, cerca del 29 %

// ---------------------------------------------------------------------------
// Colores
// ---------------------------------------------------------------------------

// Duración del pulso del sensor (µs) con los filtros rojo, verde y azul.
// Depende de la cinta, de la distancia y de la luz: hay que recalibrar.
struct Color {
  const char *nombre;
  int rojo, verde, azul;
  int notas[3];  // Hz
};

const Color COLORES[] = {
  {"rojo",     215, 211, 137, {130, 587, 659}},
  {"azul",     247, 142,  96, {392, 440, 494}},
  {"verde",    202, 188, 227, {349, 392, 440}},
  {"naranja",  156, 251, 233, {294, 330, 349}},
  {"amarillo", 112, 131, 186, {659, 698, 784}},
};
const int NUM_COLORES = sizeof(COLORES) / sizeof(COLORES[0]);
const int SIN_COLOR = -1;
const int TOLERANCIA = 33;                   // µs
const unsigned long ESPERA_PULSO = 20000;    // µs
const unsigned long DURACION_NOTA = 500;     // ms, en modo color

// ---------------------------------------------------------------------------
// Melodía del modo automático: tema del «Himno a la Alegría» (Beethoven)
// ---------------------------------------------------------------------------

const int SOL4 = 392, DO5 = 523, RE5 = 587, MI5 = 659, FA5 = 698, SOL5 = 784;

struct Nota {
  int frecuencia;  // Hz
  int corcheas;
};

const Nota MELODIA[] = {
  {MI5, 2}, {MI5, 2}, {FA5, 2}, {SOL5, 2}, {SOL5, 2}, {FA5, 2}, {MI5, 2}, {RE5, 2},
  {DO5, 2}, {DO5, 2}, {RE5, 2}, {MI5, 2},  {MI5, 3},  {RE5, 1}, {RE5, 4},

  {MI5, 2}, {MI5, 2}, {FA5, 2}, {SOL5, 2}, {SOL5, 2}, {FA5, 2}, {MI5, 2}, {RE5, 2},
  {DO5, 2}, {DO5, 2}, {RE5, 2}, {MI5, 2},  {RE5, 3},  {DO5, 1}, {DO5, 4},

  {RE5, 2}, {RE5, 2}, {MI5, 2}, {DO5, 2},  {RE5, 2},  {MI5, 1}, {FA5, 1}, {MI5, 2}, {DO5, 2},
  {RE5, 2}, {MI5, 1}, {FA5, 1}, {MI5, 2},  {RE5, 2},  {DO5, 2}, {RE5, 2}, {SOL4, 4},

  {MI5, 2}, {MI5, 2}, {FA5, 2}, {SOL5, 2}, {SOL5, 2}, {FA5, 2}, {MI5, 2}, {RE5, 2},
  {DO5, 2}, {DO5, 2}, {RE5, 2}, {MI5, 2},  {RE5, 3},  {DO5, 1}, {DO5, 4},
};
const int NUM_NOTAS = sizeof(MELODIA) / sizeof(MELODIA[0]);
const unsigned long CORCHEA = 250;           // ms, 120 negras por minuto
const unsigned long SEPARACION = 40;         // ms de silencio entre notas

// ---------------------------------------------------------------------------
// Estado
// ---------------------------------------------------------------------------

bool modoAutomatico = false;
int colorActual = SIN_COLOR;
int indiceNota = 0;
unsigned long inicioNota = 0;

int frecuenciaBocina = 0;
int frecuenciaFlyback = 0;

void setup() {
  // Las salidas se apagan antes que cualquier otra cosa
  ledcAttachChannel(PIN_BOCINA, 2000, BITS_PWM, CANAL_BOCINA);
  ledcAttachChannel(PIN_FLYBACK, 5000, BITS_PWM, CANAL_FLYBACK);
  ledcWrite(PIN_BOCINA, 0);
  ledcWrite(PIN_FLYBACK, 0);

  Serial.begin(115200);

  pinMode(PIN_S0, OUTPUT);
  pinMode(PIN_S1, OUTPUT);
  pinMode(PIN_S2, OUTPUT);
  pinMode(PIN_S3, OUTPUT);
  pinMode(PIN_SENSOR, INPUT);
  pinMode(PIN_MODO, INPUT);
  pinMode(PIN_SEL_BOCINA, INPUT);
  pinMode(PIN_SEL_FLYBACK, INPUT);

  // Salida del sensor al 20 % de su frecuencia
  digitalWrite(PIN_S0, HIGH);
  digitalWrite(PIN_S1, LOW);

  Serial.println("Caja musical lista. Modo color.");
}

void loop() {
  if (botonPulsado()) {
    modoAutomatico = !modoAutomatico;
    colorActual = SIN_COLOR;
    indiceNota = 0;
    inicioNota = millis();
    Serial.println(modoAutomatico ? "Modo automático" : "Modo color");
  }

  if (modoAutomatico) {
    reproducirMelodia();
  } else {
    reproducirColor();
  }
}

// Devuelve true una sola vez por pulsación, con antirrebote de 50 ms
bool botonPulsado() {
  static bool lecturaAnterior = false;
  static bool estable = false;
  static unsigned long cambio = 0;

  bool lectura = digitalRead(PIN_MODO) == HIGH;
  if (lectura != lecturaAnterior) {
    lecturaAnterior = lectura;
    cambio = millis();
  }
  if (lectura != estable && millis() - cambio >= 50) {
    estable = lectura;
    return estable;
  }
  return false;
}

// ---------------------------------------------------------------------------
// Modos
// ---------------------------------------------------------------------------

void reproducirColor() {
  int color = leerColor();

  // Sin color a la vista se mantiene la última secuencia
  if (color != SIN_COLOR && color != colorActual) {
    colorActual = color;
    indiceNota = 0;
    inicioNota = millis();
    Serial.print("Color: ");
    Serial.println(COLORES[color].nombre);
  }

  if (colorActual == SIN_COLOR) {
    sonar(0);
    return;
  }

  if (millis() - inicioNota >= DURACION_NOTA) {
    indiceNota = (indiceNota + 1) % 3;
    inicioNota = millis();
  }
  sonar(COLORES[colorActual].notas[indiceNota]);
}

void reproducirMelodia() {
  unsigned long duracion = MELODIA[indiceNota].corcheas * CORCHEA;
  unsigned long transcurrido = millis() - inicioNota;

  if (transcurrido >= duracion) {
    indiceNota = (indiceNota + 1) % NUM_NOTAS;
    inicioNota = millis();
    transcurrido = 0;
    duracion = MELODIA[indiceNota].corcheas * CORCHEA;
  }
  sonar(transcurrido < duracion - SEPARACION ? MELODIA[indiceNota].frecuencia : 0);
}

// ---------------------------------------------------------------------------
// Sensor de color
// ---------------------------------------------------------------------------

int medirFiltro(int s2, int s3) {
  digitalWrite(PIN_S2, s2);
  digitalWrite(PIN_S3, s3);
  return pulseIn(PIN_SENSOR, LOW, ESPERA_PULSO);  // 0 si no hay señal
}

int leerColor() {
  int rojo = medirFiltro(LOW, LOW);
  int verde = medirFiltro(HIGH, HIGH);
  int azul = medirFiltro(LOW, HIGH);

  // Los rangos de verde y naranja se solapan: gana el color más cercano
  int mejor = SIN_COLOR;
  int menorDistancia = 3 * TOLERANCIA + 1;
  for (int i = 0; i < NUM_COLORES; i++) {
    int dRojo = abs(rojo - COLORES[i].rojo);
    int dVerde = abs(verde - COLORES[i].verde);
    int dAzul = abs(azul - COLORES[i].azul);
    int distancia = dRojo + dVerde + dAzul;

    if (dRojo <= TOLERANCIA && dVerde <= TOLERANCIA && dAzul <= TOLERANCIA &&
        distancia < menorDistancia) {
      mejor = i;
      menorDistancia = distancia;
    }
  }
  return mejor;
}

// ---------------------------------------------------------------------------
// Salidas
// ---------------------------------------------------------------------------

// Envía la nota a la salida elegida y apaga la otra. Con 0 Hz apaga las dos.
void sonar(int frecuencia) {
  bool bocina = digitalRead(PIN_SEL_BOCINA) == HIGH;
  bool flyback = digitalRead(PIN_SEL_FLYBACK) == HIGH;

  escribirBocina(bocina ? frecuencia : 0);
  escribirFlyback(flyback ? frecuencia : 0);
}

void escribirBocina(int frecuencia) {
  if (frecuencia == frecuenciaBocina) return;
  frecuenciaBocina = frecuencia;
  if (frecuencia > 0) {
    ledcWriteTone(PIN_BOCINA, frecuencia);
  } else {
    ledcWrite(PIN_BOCINA, 0);
  }
}

// El flyback trabaja entre 4 y 7 kHz, así que las notas (130 a 988 Hz) se
// trasladan a ese rango. Se conserva el orden de las notas, no su afinación.
void escribirFlyback(int frecuencia) {
  if (frecuencia == frecuenciaFlyback) return;
  frecuenciaFlyback = frecuencia;
  if (frecuencia > 0) {
    ledcWriteTone(PIN_FLYBACK, constrain(map(frecuencia, 130, 988, 4000, 7000), 4000, 7000));
    ledcWrite(PIN_FLYBACK, CICLO_FLYBACK);
  } else {
    ledcWrite(PIN_FLYBACK, 0);
  }
}

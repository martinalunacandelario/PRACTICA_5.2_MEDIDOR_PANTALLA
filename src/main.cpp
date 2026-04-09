#include <Arduino.h>                      // Incluye las funciones básicas de Arduino (setup, loop, delay, etc.)
#include <Wire.h>                         // Incluye la librería para comunicación I2C
#include <Adafruit_GFX.h>                 // Incluye la librería de funciones gráficas (texto, formas, etc.)
#include <Adafruit_SSD1306.h>             // Incluye la librería específica para controlar OLED SSD1306

// --- Configuración de la pantalla OLED ---
#define SCREEN_WIDTH 128                  // Define el ancho de la pantalla en píxeles (128 píxeles)
#define SCREEN_HEIGHT 64                  // Define el alto de la pantalla en píxeles (64 píxeles)
#define OLED_RESET -1                     // Define el pin de reset (-1 si no se usa pin dedicado)
#define SCREEN_ADDRESS 0x3C               // Define la dirección I2C de la pantalla (obtenida del escaneo)
#define SDA_PIN 21                        // Define el pin de datos I2C en ESP32 (GPIO21)
#define SCL_PIN 22                        // Define el pin de reloj I2C en ESP32 (GPIO22)

// --- Configuración del sensor de temperatura y humedad ---
#define SENSOR_ADDR 0x38                  // Define la dirección I2C del sensor (obtenida del escaneo)

// Crear instancia del display
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);  // Crea objeto display con parámetros configurados

// Variables para almacenar las mediciones
float temperatura = 0.0;                  // Variable para almacenar la temperatura en grados Celsius
float humedad = 0.0;                      // Variable para almacenar la humedad en porcentaje
unsigned long lastMeasureTime = 0;        // Variable para controlar el tiempo entre mediciones
const unsigned long measureInterval = 2000; // Intervalo entre mediciones (2000 milisegundos = 2 segundos)

// ========== FUNCIÓN PARA LEER EL SENSOR ==========
bool leerSensorTemperaturaHumedad(float &temp, float &hum) {  // Función que lee el sensor y devuelve true si es exitosa
  // --- 1. Enviar comando para iniciar la medición ---
  Wire.beginTransmission(SENSOR_ADDR);     // Inicia la comunicación con el sensor en dirección 0x38
  Wire.write(0xAC);                        // Envía el primer byte del comando de medición (0xAC)
  Wire.write(0x33);                        // Envía el segundo byte del comando de medición (0x33)
  Wire.write(0x00);                        // Envía el tercer byte del comando de medición (0x00)
  uint8_t error = Wire.endTransmission();  // Finaliza la transmisión y guarda el código de error (0=éxito)
  
  if (error != 0) {                        // Si el código de error no es 0 (hubo fallo en la comunicación)
    return false;                          // Retorna false indicando error de comunicación
  }

  // Esperar a que el sensor realice la medición (mínimo 80ms)
  delay(100);                              // Espera 100 milisegundos para que el sensor complete la medición

  // --- 2. Leer los datos (6 bytes de datos + 1 byte de CRC) ---
  Wire.requestFrom(SENSOR_ADDR, 7);        // Solicita 7 bytes de datos desde el sensor
  
  if (Wire.available() < 7) {              // Si hay menos de 7 bytes disponibles en el buffer I2C
    return false;                          // Retorna false indicando error de lectura
  }

  // Leer los 7 bytes
  uint8_t data[7];                         // Crea un array de 7 bytes para almacenar los datos recibidos
  for (int i = 0; i < 7; i++) {            // Bucle que se repite 7 veces (índices 0 al 6)
    data[i] = Wire.read();                 // Lee un byte del buffer I2C y lo guarda en la posición i del array
  }

  // Verificar el bit de calibración (bit 3 del primer byte)
  if (!(data[0] & 0x08)) {                 // Comprueba si el bit 3 del primer byte NO está activado (sensor no calibrado)
    return false;                          // Retorna false indicando sensor no calibrado
  }

  // --- 3. Calcular la Humedad ---
  // Los datos de humedad son de 20 bits: data[1] (bits altos), data[2], y data[3] (bits bajos)
  uint32_t humidity_raw = ((uint32_t)data[1] << 12) | ((uint32_t)data[2] << 4) | (data[3] >> 4);
  // Concatena los bits: data[1] se desplaza 12 posiciones, data[2] se desplaza 4 posiciones, y data[3] se desplaza 4 a la derecha
  hum = humidity_raw * 100.0f / 1048576.0f;  // Convierte el valor crudo a porcentaje (2^20 = 1048576)

  // --- 4. Calcular la Temperatura ---
  // Los datos de temperatura son de 20 bits: data[3] (bits bajos), data[4], data[5]
  uint32_t temperature_raw = ((uint32_t)(data[3] & 0x0F) << 16) | ((uint32_t)data[4] << 8) | data[5];
  // Extrae los 4 bits bajos de data[3], los desplaza 16 posiciones, y concatena con data[4] y data[5]
  temp = temperature_raw * 200.0f / 1048576.0f - 50.0f;
  // Convierte el valor crudo a grados Celsius (rango: -50°C a +150°C)

  return true;                             // Retorna true indicando que la lectura fue exitosa
}

// ========== FUNCIÓN PARA MOSTRAR DATOS EN PANTALLA ==========
void mostrarDatosEnPantalla(float temp, float hum, bool sensorOk) {
  display.clearDisplay();                  // Limpia el buffer de la pantalla (todo negro)
  
  // --- Dibujar marco decorativo ---
  display.drawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);  // Dibuja un rectángulo en todo el perímetro de la pantalla
  display.drawRect(2, 2, SCREEN_WIDTH - 4, SCREEN_HEIGHT - 4, SSD1306_WHITE); // Dibuja un segundo rectángulo interior
  
  // --- Título ---
  display.setTextSize(1);                  // Establece tamaño de texto a 1 (normal)
  display.setTextColor(SSD1306_WHITE);     // Establece color blanco (único color en OLED monocromo)
  display.setCursor(25, 5);                // Posiciona cursor en (25,5) - centrado aproximadamente
  display.println("TEMPERATURA Y HUMEDAD"); // Imprime el título y hace salto de línea
  
  // --- Línea separadora ---
  display.drawLine(10, 15, SCREEN_WIDTH - 10, 15, SSD1306_WHITE);  // Dibuja línea horizontal separadora en y=15
  
  if (!sensorOk) {                         // Si el sensor no responde o hay error
    display.setTextSize(1);                // Establece tamaño de texto normal
    display.setCursor(15, 30);             // Posiciona cursor en (15,30)
    display.println("ERROR DE LECTURA");   // Imprime mensaje de error
    display.setCursor(10, 42);             // Posiciona cursor en (10,42)
    display.println("Verifique el sensor"); // Imprime mensaje de sugerencia
    display.setCursor(20, 54);             // Posiciona cursor en (20,54)
    display.println("I2C addr: 0x38");     // Imprime la dirección I2C del sensor esperada
  } else {                                 // Si la lectura fue exitosa
    // --- Mostrar ícono de temperatura (termómetro simple) ---
    display.fillCircle(20, 32, 6, SSD1306_WHITE);   // Dibuja círculo relleno (bulbo del termómetro)
    display.fillRect(17, 24, 6, 12, SSD1306_WHITE); // Dibuja rectángulo (columna del termómetro)
    display.fillCircle(20, 32, 3, SSD1306_BLACK);   // Dibuja círculo negro dentro (efecto hueco)
    
    // --- Mostrar valor de temperatura ---
    display.setTextSize(2);                // Cambia a tamaño de texto 2 (doble tamaño)
    display.setCursor(35, 26);             // Posiciona cursor en (35,26) - junto al termómetro
    display.print(temp, 1);                // Imprime temperatura con 1 decimal
    display.setTextSize(1);                // Vuelve a tamaño normal para el símbolo
    display.print(" C");                   // Imprime " C" (grados Celsius)
    
    // --- Mostrar ícono de humedad (gota de agua) ---
    display.fillCircle(20, 55, 5, SSD1306_WHITE);   // Dibuja círculo (parte inferior de la gota)
    display.fillTriangle(15, 52, 25, 52, 20, 42, SSD1306_WHITE); // Dibuja triángulo (parte superior de la gota)
    display.fillCircle(20, 55, 2, SSD1306_BLACK);   // Dibuja círculo negro dentro (efecto hueco)
    
    // --- Mostrar valor de humedad ---
    display.setTextSize(2);                // Cambia a tamaño de texto 2 (doble tamaño)
    display.setCursor(35, 48);             // Posiciona cursor en (35,48) - junto a la gota
    display.print(hum, 1);                 // Imprime humedad con 1 decimal
    display.setTextSize(1);                // Vuelve a tamaño normal para el símbolo
    display.print(" %");                   // Imprime " %" (símbolo de porcentaje)
  }
  
  display.display();                       // Envía el buffer a la pantalla física para mostrar
}

// ========== FUNCIÓN PARA MOSTRAR DATOS EN MONITOR SERIE ==========
void mostrarDatosEnSerie(float temp, float hum, bool sensorOk) {
  if (!sensorOk) {                         // Si el sensor no responde o hay error
    Serial.println("ERROR: No se pudo leer el sensor"); // Envía mensaje de error al monitor serie
    return;                                // Sale de la función
  }
  
  // Envía los datos formateados al monitor serie
  Serial.print("Temperatura: ");           // Envía texto "Temperatura: "
  Serial.print(temp, 1);                   // Envía temperatura con 1 decimal
  Serial.println(" °C");                   // Envía " °C" y salta de línea
  
  Serial.print("Humedad: ");               // Envía texto "Humedad: "
  Serial.print(hum, 1);                    // Envía humedad con 1 decimal
  Serial.println(" %");                    // Envía " %" y salta de línea
  
  Serial.println("-------------------------"); // Envía línea separadora
}

// ========== SETUP ==========
void setup() {
  Serial.begin(115200);                    // Inicia la comunicación serie a 115200 baudios
  Serial.println("\n=== INICIANDO SENSOR Y PANTALLA ==="); // Mensaje de inicio en monitor serie
  
  // Inicializar bus I2C
  Wire.begin(SDA_PIN, SCL_PIN);            // Inicializa el bus I2C con los pines definidos (SDA=21, SCL=22)
  Serial.println("Bus I2C inicializado en pines SDA=21, SCL=22"); // Mensaje de confirmación
  
  // Inicializar la pantalla OLED
  if(!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {  // Intenta inicializar la pantalla OLED
    Serial.println("ERROR: No se pudo inicializar la pantalla SSD1306"); // Mensaje de error
    Serial.println("Verifica las conexiones I2C (SDA=21, SCL=22)"); // Sugerencia para solucionar
    for(;;);                               // Bucle infinito (detiene la ejecución del programa)
  }
  
  Serial.println("Pantalla OLED inicializada correctamente!"); // Mensaje de éxito
  Serial.println("Sensor esperado en direccion 0x38 (AHT20/DHT20)"); // Información del sensor esperado
  
  // Configuración inicial de la pantalla
  display.clearDisplay();                  // Limpia el buffer de la pantalla
  display.setTextSize(1);                  // Establece tamaño de texto normal
  display.setTextColor(SSD1306_WHITE);     // Establece color blanco
  display.setCursor(0, 0);                 // Posiciona cursor en esquina superior izquierda
  
  // Mostrar mensaje de inicio en pantalla
  display.println("SENSOR Y PANTALLA");    // Imprime título y salta línea
  display.println("===============");      // Imprime línea decorativa y salta línea
  display.println("");                     // Imprime línea vacía
  display.println("Iniciando...");         // Imprime "Iniciando..."
  display.println("");                     // Imprime línea vacía
  display.println("Sensor: 0x38");         // Imprime dirección del sensor
  display.println("Pantalla: 0x3C");       // Imprime dirección de la pantalla
  display.display();                       // Envía el buffer a la pantalla física
  
  delay(3000);                             // Espera 3000 milisegundos (3 segundos) para leer mensaje inicial
  
  lastMeasureTime = millis();              // Guarda el tiempo actual como referencia para la primera medición
}

// ========== LOOP ==========
void loop() {
  // Verificar si ha pasado el intervalo de medición
  if(millis() - lastMeasureTime >= measureInterval) {  // Si ha pasado el tiempo de medición (2 segundos)
    lastMeasureTime = millis();            // Actualiza el tiempo de referencia al momento actual
    
    // Leer el sensor de temperatura y humedad
    bool lecturaExitosa = leerSensorTemperaturaHumedad(temperatura, humedad);  // Llama a la función de lectura
    
    if(lecturaExitosa) {                   // Si la lectura fue exitosa
      // Mostrar los datos en el monitor serie
      mostrarDatosEnSerie(temperatura, humedad, true);  // Llama a función para mostrar en serie
    } else {                               // Si hubo error en la lectura
      Serial.println("ERROR: No se pudo leer el sensor"); // Envía mensaje de error al monitor serie
    }
    
    // Mostrar los datos en la pantalla OLED (si hay error, también se muestra)
    mostrarDatosEnPantalla(temperatura, humedad, lecturaExitosa);  // Llama a función para mostrar en pantalla
  }
  
  // Pequeña pausa para no saturar el procesador
  delay(10);                               // Espera 10 milisegundos antes de repetir el loop
}


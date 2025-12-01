/**************************CrowPanel Pico HMI Display Example Code************************
Code Version:	1.0
Suitable for:	CrowPanel Pico HMI Display
Product link:	https://www.elecrow.com/display/esp-hmi-display/crowpanel-pico-display.html
Code	  link:	https://github.com/Elecrow-RD/CrowPanel-Pico-Display-Course-File
Lesson	link:	https://www.youtube.com/watch?v=I0zDu-XYJ8E
Description	:	The code is currently available based on the course on YouTube, 
				        if you have any questions, please refer to the Lesson 01.
**************************************************************/


/*******************************************************************************
   Config the display driver and touch pin in User_Setup.h
 ******************************************************************************/
#include <TFT_eSPI.h>
#include <SPI.h>
#include <Arduino.h>
TFT_eSPI tft = TFT_eSPI(); /* TFT entity */

/**************************LVGL and UI************************
if you want to use the LVGL demo. you need to include <demos/lv_demos.h> and <examples/lv_examples.h>. 
if not, please do not include it. It will waste your Flash space.
**************************************************************/
#include <lvgl.h>
#include "ui.h"
// #include <demos/lv_demos.h>
// #include <examples/lv_examples.h>
/**************************LVGL and UI END************************/

/*******************************************************************************
 * Please define the corresponding macros based on the board you have purchased.
 * CrowPanel_24 means CrowPanel Pico Display 2.4inch Board
 * CrowPanel_28 means CrowPanel Pico Display 2.8inch Board
 * CrowPanel_35 means CrowPanel Pico Display 3.5inch Board
 ******************************************************************************/
// #define CrowPanel_24
//#define CrowPanel_28
#define CrowPanel_35
const uint RELAY_PINS[] = { 28, 27, 26 };  // Removido pin 21, ahora se usa como entrada
const uint RELAY_PULSE_DURATION = 500;  // Duración del pulso en milisegundos (ajustable)
const uint VOLTAGE_DETECT_PIN = 21;  // Pin 21 para detectar entrada de voltaje

// Funciones para controlar los relés desde los botones (pulso momentáneo)
extern "C" void toggleRelay1();  // Botón 1 -> Relé pin 26
extern "C" void toggleRelay2();  // Botón 2 -> Relé pin 27
extern "C" void toggleRelay3();  // Botón 3 -> Relé pin 28

/*******************************************************************************
 * DETECCIÓN DE VOLTAJE EN PIN 21
 * 
 * CONEXIÓN:
 * - El cable ROJO (positivo) se conecta al PIN 21
 * - El cable NEGRO (negativo) NO se conecta porque la placa ya tiene GND común
 * 
 * IMPORTANTE:
 * - El voltaje máximo que puede detectar es 3.3V (máximo seguro para Raspberry Pi Pico)
 * - Si el voltaje de entrada es mayor a 3.3V, usar un divisor de voltaje
 * - Ejemplo para 5V: usar resistencias de 10kΩ y 20kΩ para dividir a ~3.3V
 * 
 *******************************************************************************/
// Variables para detección de voltaje en pin 21
bool voltageDetected = false;
bool lastVoltageState = false;
unsigned long lastVoltageCheck = 0;
const unsigned long VOLTAGE_CHECK_INTERVAL = 50;  // Verificar cada 50ms

// Función pública para obtener el estado del voltaje (disponible desde otros archivos)
extern "C" bool isVoltageDetected() {
  return voltageDetected;
}

#if defined (CrowPanel_35)
/*screen resolution*/
static const uint16_t screenWidth  = 320;
static const uint16_t screenHeight = 480;
uint16_t calData[5] = { 324, 3375, 253, 3553, 2 }; //{ 192, 3590, 335, 3362, 1  };
#elif defined (CrowPanel_24)
static const uint16_t screenWidth  = 320;
static const uint16_t screenHeight = 240;
uint16_t calData[5] = { 412, 3388, 380, 3303, 3 };
#elif defined (CrowPanel_28)
static const uint16_t screenWidth  = 320;
static const uint16_t screenHeight = 240;
uint16_t calData[5] = { 208, 3520, 380, 3373, 1 };
#endif

static lv_disp_draw_buf_t draw_buf;
static lv_color_t buf1[ screenWidth * screenHeight / 5 ];  // Optimized: larger buffer for faster rendering


//_______________________
/* display flash */
void my_disp_flush( lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p )
{
  uint32_t w = ( area->x2 - area->x1 + 1 );
  uint32_t h = ( area->y2 - area->y1 + 1 );

  tft.startWrite();
  tft.setAddrWindow( area->x1, area->y1, w, h );
  tft.pushColors( ( uint16_t * )&color_p->full, w * h, true );
  tft.endWrite();

  lv_disp_flush_ready( disp );
}

uint16_t touchX, touchY;
/*touch read*/
void my_touchpad_read( lv_indev_drv_t * indev_driver, lv_indev_data_t * data )
{

  bool touched = tft.getTouch( &touchX, &touchY, 600);
  if ( !touched )
  {
    data->state = LV_INDEV_STATE_REL;
  }
  else
  {
    data->state = LV_INDEV_STATE_PR;

    /*set location*/
    data->point.x = touchX;
    data->point.y = touchY;

    Serial.print( "Data x " );
    Serial.println( touchX );

    Serial.print( "Data y " );
    Serial.println( touchY );
  }
}

void initializeRelays(){
  for(int i = 0; i < sizeof(RELAY_PINS) / sizeof(RELAY_PINS[0]); i++){
    pinMode(RELAY_PINS[i], OUTPUT);
    digitalWrite(RELAY_PINS[i], HIGH);
  }
  
  // Configurar pin 21 como entrada para detectar voltaje
  // INPUT_PULLDOWN: cuando no hay voltaje, el pin leerá LOW (0V)
  // Cuando hay voltaje positivo (3.3V o más), leerá HIGH
  pinMode(VOLTAGE_DETECT_PIN, INPUT_PULLDOWN);
  Serial.println("Pin 21 configurado como entrada para detección de voltaje");
}

// Callback para apagar el relé después del pulso
void turnOffRelay(lv_timer_t * timer) {
  int pin = (int)(uintptr_t)timer->user_data;
  digitalWrite(pin, HIGH);  // Apagar relé
  Serial.print("Relé pin ");
  Serial.print(pin);
  Serial.println(" APAGADO (fin del pulso)");
  lv_timer_del(timer);  // Eliminar el timer
}

// Función para controlar el relé del pin 26 (Botón 1) - Pulso momentáneo
void toggleRelay1(){
  digitalWrite(26, LOW);  // Encender relé
  Serial.println("Relé pin 26 (Botón 1): ENCENDIDO (pulso momentáneo)");
  
  // Crear timer para apagar después del pulso
  lv_timer_t * timer = lv_timer_create(turnOffRelay, RELAY_PULSE_DURATION, (void*)26);
  lv_timer_set_repeat_count(timer, 1);  // Ejecutar solo una vez
}

// Función para controlar el relé del pin 27 (Botón 2) - Pulso momentáneo
void toggleRelay2(){
  digitalWrite(27, LOW);  // Encender relé
  Serial.println("Relé pin 27 (Botón 2): ENCENDIDO (pulso momentáneo)");
  
  // Crear timer para apagar después del pulso
  lv_timer_t * timer = lv_timer_create(turnOffRelay, RELAY_PULSE_DURATION, (void*)27);
  lv_timer_set_repeat_count(timer, 1);  // Ejecutar solo una vez
}

// Función para controlar el relé del pin 28 (Botón 3) - Pulso momentáneo
void toggleRelay3(){
  digitalWrite(28, LOW);  // Encender relé
  Serial.println("Relé pin 28 (Botón 3): ENCENDIDO (pulso momentáneo)");
  
  // Crear timer para apagar después del pulso
  lv_timer_t * timer = lv_timer_create(turnOffRelay, RELAY_PULSE_DURATION, (void*)28);
  lv_timer_set_repeat_count(timer, 1);  // Ejecutar solo una vez
}

void setup()
{
  Serial.begin(9600);

  //Display Prepare
  tft.begin();
  tft.setRotation(0);
  tft.setTouch(calData);
  tft.fillScreen(TFT_BLACK);
  delay(100);

  //lvgl init
  lv_init();
  
  lv_disp_draw_buf_init( &draw_buf, buf1, NULL, screenWidth * screenHeight / 5 );  // Optimized: matches buffer size

  /* Initialize the display */
  static lv_disp_drv_t disp_drv;
  lv_disp_drv_init( &disp_drv );
  /* Change the following line to your display resolution */
  disp_drv.hor_res = screenWidth;
  disp_drv.ver_res = screenHeight;
  disp_drv.flush_cb = my_disp_flush;
  disp_drv.draw_buf = &draw_buf;
  lv_disp_drv_register( &disp_drv );

  /* Initialize the (dummy) input device driver */
  static lv_indev_drv_t indev_drv;
  lv_indev_drv_init( &indev_drv );
  indev_drv.type = LV_INDEV_TYPE_POINTER;
  indev_drv.read_cb = my_touchpad_read;
  lv_indev_drv_register( &indev_drv );

  tft.fillScreen(TFT_BLACK);

//  lv_demo_widgets();    // LVGL demo

  ui_init();
  initializeRelays();

  Serial.println( "Setup done" );
}

// Función para detectar voltaje en el pin 21
void checkVoltageInput() {
  unsigned long currentMillis = millis();
  
  // Verificar periódicamente para evitar leer demasiado rápido
  if (currentMillis - lastVoltageCheck >= VOLTAGE_CHECK_INTERVAL) {
    lastVoltageCheck = currentMillis;
    
    // Leer el estado del pin 21
    bool currentState = digitalRead(VOLTAGE_DETECT_PIN);
    
    // Detectar cambios de estado (flancos)
    if (currentState != lastVoltageState) {
      lastVoltageState = currentState;
      
      if (currentState == HIGH) {
        // Se detectó voltaje (cable rojo conectado con voltaje positivo)
        voltageDetected = true;
        Serial.println("*** VOLTAJE DETECTADO EN PIN 21 ***");
        // Aquí puedes agregar la lógica que quieras ejecutar cuando se detecte voltaje
        // Por ejemplo: activar un relé, mostrar un mensaje, etc.
      } else {
        // El voltaje se perdió (cable desconectado o voltaje = 0)
        voltageDetected = false;
        Serial.println("*** VOLTAJE PERDIDO EN PIN 21 ***");
        // Aquí puedes agregar la lógica cuando se pierde el voltaje
      }
    }
    
    // Opcional: imprimir estado continuo (comentado para evitar spam en Serial)
    // Serial.print("Pin 21 estado: ");
    // Serial.println(currentState ? "HIGH (voltaje presente)" : "LOW (sin voltaje)");
  }
}

void loop()
{
  lv_timer_handler();
  checkVoltageInput();  // Verificar voltaje en pin 21
  delay(1);  // Optimized: reduced from 5ms to 1ms for better responsiveness
}









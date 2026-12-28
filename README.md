# Controlar un Agrónic 2000 con un ESP32

*[English](README.en.md)*

Cómo arrancar y parar un motor diésel de riego de forma remota con un ESP32, **sin sustituir al
programador** Agrónic 2000 (Progrés) ni tocar su interior: el ESP32 solo cierra sus entradas digitales, como
haría un contacto, y lee el presostato de aceite.

No es ingeniería inversa del aparato: sale del manual, de medir en los bornes y de probar.

> ⚠️ **Un motor que arranca solo puede matar.** Bloquea el arranque en el cuadro antes de trabajar en él,
> mantén la seta de emergencia y las protecciones, y no uses el ESP32 como elemento de seguridad. Lo que
> sigue funciona en una instalación concreta; comprueba la tuya. Úsalo bajo tu responsabilidad.

## La idea

**El Agrónic manda; el ESP32 solo pulsa sus entradas.** El arranque, los reintentos y la protección por
aceite siguen siendo del Agrónic. Así no hay dos sistemas peleando por el mismo motor, y si el ESP32 falla,
todo sigue como antes.

## Entradas usadas

| Entrada | Función en el Agrónic | Para qué | ESP32 |
|---|---|---|---|
| E1 | IP, inicio de programa | Arrancar | Salida, GPIO25 |
| E2 | AT, avería temporal | Parar | Salida, GPIO27 |
| E5 | PA, presostato de aceite | Saber si gira | Lectura, GPIO26 |

Los números de entrada son los de esta instalación: las funciones se asignan en la configuración del Agrónic.

## Conexionado

Todo va aislado con optoacopladores PC817. Las masas del ESP32 y del Agrónic **no se unen**.

```text
ARRANQUE Y PARO (uno igual para cada uno)

 GPIO25 / GPIO27 --[R]--+            +-- colector --- borne + de la entrada (E1 / E2)
                        | LED PC817  |
 GND ESP32 -------------+            +-- emisor ----- borne - de la entrada


LECTURA DEL PRESOSTATO (en paralelo, sin cortar el lazo)

 lazo + --[ 47 kOhm ]---+            +-- colector --- GPIO26 (INPUT_PULLUP)
                        | LED PC817  |
 lazo - ----------------+            +-- emisor ----- GND ESP32

 LOW = motor en marcha (en esta instalación)
```

- **El dibujo sale de nuestras notas y su polaridad está sin verificar** sobre el cableado real.
- El transistor del PC817 tiene polaridad: mide antes con un polímetro qué borne de la entrada es el positivo.
- Muchos módulos PC817 ya llevan la resistencia del LED. Si no, calcúlala para 3,3 V.

## Lo que nos costó averiguar

1. **El arranque necesita un pulso de más de 60 s.** Con la entrada IP, el programa solo empieza si está
   activa *en el momento en que el reloj cambia de minuto*. Un pulso corto funciona unas veces y otras no.
   Con 70 s siempre pilla un cambio de minuto.
2. **El paro es inmediato.** A la entrada AT le bastan 5 s, siempre que su retraso de detección sea menor.
   Para el programa en curso, lo haya iniciado quien lo haya iniciado. Ojo: en una *secuencia* solo para el
   paso actual y empieza el siguiente (manual del Agrónic 2000, pág. 18).
3. **La lectura del presostato no puede cargar la línea.** Con una resistencia de 3,3 kΩ, el lazo de 24 V
   caía a 7,5 V, el Agrónic dejaba de ver el presostato y el motor no arrancaba. **Con 47 kΩ** funciona. Pasa
   poca corriente por el LED (unos 0,5 mA), pero basta para el pull-up interno del ESP32.
4. **Mejor no usar GPIO14 para el arranque.** Hay quien ha visto pulsos en ese pin mientras el ESP32 se enciende.
   Nosotros no lo hemos medido, pero en una señal de arranque no compensa el riesgo. Este ejemplo usa GPIO25.
5. **El tiempo de riego del programa es tu red de seguridad.** Si el ESP32 no llega a mandar el paro, el
   Agrónic para el motor al cumplirlo. No lo pongas más largo de lo necesario.
6. **Alimentación:** con el USB de un portátil el ESP32 se reiniciaba en bucle por caída de tensión. Usa una
   fuente estable de 2 A.

## El programa

[`src/main.cpp`](src/main.cpp) es un ejemplo mínimo para PlatformIO, sin red ni servicios externos. Se maneja
por el puerto serie a 115200: `a` arranca, `p` para, `e` muestra el estado.

- Pulsos sin bloquear y nunca dos a la vez; el paro tiene prioridad.
- Comprueba cada orden con el presostato. Si el motor no para en 60 s, repite el paro una vez.
- Watchdog: si el programa se cuelga, se reinicia y los contactos se abren.

**Estado:** el conexionado y los tiempos están probados en una instalación real, que usa GPIO14 para el
arranque. Este ejemplo reducido compila, pero no se ha probado en una placa.

Prueba primero **con las entradas del Agrónic desconectadas**, mirando los LED de los optoacopladores.

---

Licencia [MIT](LICENSE). Proyecto independiente, sin relación con Progrés. Agrónic es marca de su propietario.

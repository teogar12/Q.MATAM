# Práctica 4 - FollowLine con FreeRTOS

**Equipo: Q.MATAM - ID: 17**

## 1. Introducción

Durante el desarrollo de esta práctica hemos ido realizando diferentes modificaciones en nuestro programa con el objetivo de conseguir un robot más rápido, estable y capaz de completar el circuito de forma autónoma.

Además del seguimiento de línea, hemos trabajado en la recuperación de la línea, la detección de obstáculos, las comunicaciones con el servidor MQTT y la gestión de la memoria del Arduino mediante FreeRTOS.

A lo largo de la práctica nos hemos encontrado con diferentes problemas que nos han obligado a revisar y modificar nuestra implementación. En este blog explicamos las principales decisiones que hemos tomado, los problemas encontrados y los resultados obtenidos.




## 2. Desarrollo inicial mediante el simulador

Antes de comenzar las pruebas con el robot físico, utilizamos el simulador para desarrollar y ajustar nuestro algoritmo de seguimiento de línea.

En esta primera fase trabajamos principalmente con la normalización de los sensores infrarrojos, el cálculo del error, el controlador proporcional y la regulación de la velocidad de los motores.

Inicialmente conseguimos completar el circuito en aproximadamente 1 minuto y 3 segundos. Tras realizar diferentes ajustes en la velocidad base y en la constante proporcional Kp, conseguimos reducir el tiempo hasta aproximadamente 11,5 segundos.

Durante estas pruebas observamos que aumentar la velocidad sin ajustar correctamente el controlador provocaba que el robot tuviese dificultades para afrontar las curvas.

El simulador nos permitió experimentar con diferentes configuraciones sin necesidad de cargar continuamente el programa en el robot físico.

Sin embargo, al trasladar nuestro código al Arduino, comprobamos que los parámetros obtenidos en el simulador no proporcionaban necesariamente el mismo comportamiento en el circuito real. Factores como la iluminación, las características de los motores, el agarre de las ruedas y la respuesta de los sensores hicieron necesario realizar nuevos ajustes.

Aun así, esta primera fase nos sirvió como base para continuar desarrollando el programa e incorporar posteriormente FreeRTOS, la recuperación automática de la línea y el controlador PD.

## 3. Implementación de FreeRTOS

Una de las primeras decisiones que tomamos fue dividir nuestro programa en tres tareas, de manera que cada una se encargase de una parte diferente del funcionamiento del robot.

Tarea Prioridad Periodo 
Control  3  1 tick (aprox. 15 ms) 
Ultrasonidos 2  4 ticks (aprox. 60 ms) |
Comunicación 1 Según la recepción de mensajes 

### Tarea de control

Decidimos darle la mayor prioridad, ya que es la encargada de controlar los motores, leer los sensores infrarrojos, calcular el error y aplicar las correcciones necesarias para seguir la línea.

Posteriormente también incorporamos dentro de esta tarea la recuperación de la línea.

### Tarea de ultrasonidos

Se encarga de medir la distancia a los obstáculos y avisar a la tarea de control cuando es necesario detener el robot.

Decidimos utilizar un periodo mayor que el de control, puesto que no consideramos necesario realizar una medición de distancia cada vez que se corrige la trayectoria.

### Tarea de comunicación

Se encarga de recibir los mensajes generados por la tarea de control, construir los documentos JSON y enviarlos al ESP32. En este caso no utilizamos un periodo fijo. La tarea permanece bloqueada hasta que existe algún mensaje disponible en su cola. Para las tareas periódicas utilizamos `vTaskDelayUntil()`, ya que nos permite mantener una periodicidad más constante sin acumular el tiempo de ejecución de cada iteración.

## 4. Optimización de la comunicación entre tareas

Inicialmente utilizábamos cuatro colas para coordinar nuestras tareas:
- `detection_queue`
- `stop_queue`
- `distance_queue`
- `communication_queue`
Sin embargo, debido a los problemas de memoria que encontramos posteriormente, decidimos revisar si realmente necesitábamos todas ellas.

### Reutilización de la cola de distancias

Nos dimos cuenta de que tanto la cola de detección de obstáculos como la cola de distancias comunicaban información desde ultrasonidos hacia control.

Por tanto, decidimos utilizar una única cola para enviar ambas distancias.

La primera distancia permite avisar a control de que existe un obstáculo. Una vez desactivados los motores, ultrasonidos realiza una segunda medición para obtener una distancia más cercana a la definitiva.

### Sustitución de una cola por una notificación

La cola `stop_queue` únicamente se utilizaba para avisar a ultrasonidos de que los motores habían sido desactivados.
Como no necesitábamos enviar ningún dato adicional, decidimos sustituirla por una notificación directa entre tareas.
Desde control enviamos la notificación:
xTaskNotifyGive(ultrasound_handle);
Mientras que ultrasonidos espera a recibirla:bulTaskNotifyTake(pdTRUE, portMAX_DELAY);

Gracias a estos cambios conseguimos pasar de cuatro colas a únicamente dos, reduciendo el consumo de memoria sin perder ninguna funcionalidad.

## 5. Implementación del controlador PD

En las primeras versiones de nuestro programa utilizábamos un controlador proporcional.

Calculábamos el error a partir de las lecturas normalizadas de los tres sensores infrarrojos:

error = \frac{derecha - izquierda}{izquierda + centro + derecha}

La corrección se obtenía multiplicando el error por la constante proporcional `Kp`.

Sin embargo, al aumentar la velocidad observamos que el robot oscilaba en algunas zonas del circuito y tenía dificultades para afrontar determinadas curvas.

Por ello decidimos incorporar un término derivativo y pasar de un controlador P a un controlador PD.

float PDControl(float error, float previousError) {
    float proportional = Kp * error;
    float derivative = Kd * (error - previousError);

    return proportional + derivative;
}

De esta forma, además de tener en cuenta el error actual, también tenemos en cuenta cómo ha variado respecto a la iteración anterior.

Esto nos permite ajustar el comportamiento del robot mediante dos parámetros:

- `Kp`: intensidad de la corrección proporcional.
- `Kd`: influencia de la variación del error.

Durante las pruebas comprobamos que aumentar estos valores no siempre mejoraba el comportamiento del robot. En algunas ocasiones, una ganancia proporcional demasiado elevada provocaba mayores oscilaciones y empeoraba el tiempo de vuelta.

## 6. Recuperación automática de la línea

Otro de los principales cambios que realizamos fue implementar la recuperación automática de la línea.

En nuestra primera versión, cuando ninguno de los tres sensores detectaba la cinta negra, el robot simplemente se detenía. Esto impedía completar el circuito si se salía en alguna curva.

Para solucionarlo decidimos almacenar la última dirección en la que se encontraba la línea antes de perderla.

if (error > 0.05f) {
    lastDirection = 1;
}
else if (error < -0.05f) {
    lastDirection = -1;
}

Introdujimos un pequeño margen de error de 0.05 para evitar cambiar constantemente la última dirección debido a pequeñas variaciones de los sensores.

Cuando el robot pierde la línea, utiliza esta dirección para realizar la búsqueda:
controlMotors(searchSpeed, lastDirection * searchSpeed);

También introdujimos dos parámetros que nos permiten ajustar la recuperación:
- `searchSpeed`: velocidad utilizada durante la búsqueda.
- `searchTimeout`: tiempo máximo durante el cual el robot busca la línea.
Si el robot supera ese tiempo sin encontrarla, se detienen los motores para evitar que continúe girando indefinidamente.

### Ajuste de la detección

Durante las pruebas también observamos que el suelo amarillo provocaba que, en algunas ocasiones, el robot detectase y dejase de detectar la línea de forma intermitente.

Por ello realizamos ajustes en el umbral de detección de los sensores, pasando a probar un valor de 0.8 en lugar de 0.3.

También realizamos pruebas aumentando la velocidad y el tiempo máximo de búsqueda hasta conseguir una recuperación más rápida y fiable.

## 7. Comunicación entre Arduino y ESP32

Decidimos separar las responsabilidades del Arduino y del ESP32.

El Arduino se encarga de controlar el robot y generar los mensajes correspondientes a los diferentes eventos, mientras que el ESP32 se encarga de establecer la conexión WiFi y publicar los mensajes en el servidor MQTT.

Para comunicarnos entre ambos utilizamos el puerto serie a 9600 baudios, enviando cada mensaje JSON terminado con un salto de línea.



## 8. Problemas de memoria y optimización

Uno de los mayores problemas que encontramos durante el desarrollo fue la limitada memoria SRAM del Arduino UNO, que dispone únicamente de 2048 bytes.

Al integrar FreeRTOS y ArduinoJson comenzamos a observar diferentes comportamientos:

- El robot se bloqueaba durante la ejecución.
- Los mensajes JSON aparecían vacíos.
- Algunos mensajes se imprimían de forma incompleta.
- Aparecían errores `JSON_OVERFLOW`.

Inicialmente intentamos aumentar el tamaño de las pilas de las tareas. Sin embargo, esto provocaba que quedase todavía menos memoria disponible para el resto del programa.

### Medición de las pilas

En lugar de continuar modificando los tamaños sin conocer el consumo real, decidimos utilizar la siguiente función:

uxTaskGetStackHighWaterMark()

Esta función nos permitió conocer el mínimo espacio libre que había quedado en la pila de cada tarea durante la ejecución.

Observamos que la tarea de ultrasonidos tenía bastante memoria disponible que no estaba utilizando, mientras que la tarea de comunicación necesitaba prácticamente toda su pila.

Por ello redujimos la pila de ultrasonidos de 128 a 96 bytes, recuperando 32 bytes de memoria SRAM.

### Configuración de FreeRTOS

Durante la búsqueda del problema probamos a modificar temporalmente el parámetro `configUSE_TIMERS` de la biblioteca FreeRTOS.

#define configUSE_TIMERS 0

Esto nos permitió liberar parte de la memoria utilizada por los temporizadores software de FreeRTOS.

Sin embargo, no queríamos depender de una modificación de la biblioteca, ya que podría provocar que nuestro programa no funcionase directamente en otro ordenador.

Por ello seguimos optimizando nuestro código hasta conseguir que funcionase nuevamente con la configuración original:

#define configUSE_TIMERS 1

Finalmente conseguimos generar correctamente los mensajes JSON sin necesidad de modificar la biblioteca mediante el uso de F().

Esta optimización nos permitió aprovechar mejor los recursos disponibles en el Arduino.

## 9. Pruebas y resultados

Una vez que conseguimos integrar las diferentes funcionalidades, comenzamos a realizar pruebas modificando los parámetros del robot para reducir el tiempo de vuelta.

Principalmente realizamos ajustes sobre:

- Velocidad base.
- Constante proporcional `Kp`.
- Constante derivativa `Kd`.
- Velocidad de búsqueda.
- Tiempo máximo de búsqueda.
- Distancia de seguridad frente a obstáculos.

Durante estas pruebas comprobamos que aumentar la velocidad no siempre suponía reducir el tiempo de vuelta, ya que el robot podía perder la línea con mayor frecuencia y tener que dedicar tiempo a recuperarla.

También observamos que, al aumentar la velocidad, necesitábamos modificar la distancia de seguridad para evitar que el robot chocase con el obstáculo debido a la inercia.

Estos resultados corresponden a vueltas individuales realizadas durante los ajustes, no a medias obtenidas bajo las mismas condiciones.

## 10. Conclusiones

Durante esta práctica hemos conseguido evolucionar nuestro programa inicial hasta obtener un robot capaz de seguir la línea, recuperarla de manera autónoma, detectar obstáculos y comunicarse con el servidor MQTT.

Uno de los aspectos en los que más hemos trabajado ha sido la gestión de memoria, ya que nos ha obligado a entender mejor el funcionamiento de FreeRTOS y a revisar la manera en la que utilizábamos las colas, las pilas y las estructuras de ArduinoJson.

También hemos aprendido que conseguir un robot más rápido no consiste únicamente en aumentar la velocidad de los motores, sino en encontrar un equilibrio entre velocidad, estabilidad y capacidad de recuperación.

## 11. Extras
Además de todo lo implementado, hemos montado nuestro propio circuito en casa para poder realizar pruebas de funcionamiento. Para que funcionase en casa hemos definido un mecanismo que diferencia la conexion, el macanismo necesario para conectarse en casa o el macnismo para conectarnos a eduroam. A continuacion podemos ver un video del coche corriendo en el circuito de casa



https://github.com/user-attachments/assets/cb115bb3-4db0-41a2-b59c-9511fd512f3e


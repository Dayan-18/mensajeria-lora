# MALLA-SOS / LoRa2V · instalación local

Todo el material de trabajo de esta migración está en esta carpeta: los dos repositorios, los manuales originales, firmware y la copia instalable del APK.

## Qué quedó conectado

- `MALLASOS/`: app Android Kotlin/Compose que conserva su malla Wi-Fi Direct/DTN y agrega un puente opcional **Bluetooth Classic SPP (RFCOMM)** a `NODO-A-UPT`.
- `MALLASOS/firmware/nodo_a/nodo_a.ino`: transmite SOS y reenvía respuestas de la central y sus recibos entre Bluetooth y LoRa.
- `MALLASOS/firmware/nodo_b/nodo_b.ino`: conserva una cola persistente de SOS y cambios recibidos por LoRa, la entrega por USB y transmite respuestas de la central.
- `dashboard-sos/`: dashboard del compañero. La ubicación textual del paquete se presenta como **código de zona** (`E001` por defecto); GPS se muestra aparte cuando existe. Se conservan la cabecera binaria de 19 bytes y los formatos `MSG`/`ACK`.
- `builds/MALLA-SOS-chat-debug.apk`: APK de depuración actualizado para instalar en el teléfono.

Esta versión añade un **chat independiente por SOS** entre la central y los teléfonos que transportan el caso. Es necesario actualizar todos los teléfonos que participen y cargar los dos firmwares nuevos.

El código de zona queda guardado automáticamente al editarlo. GPS no requiere entrada manual; se adjunta la última posición válida/actual cuando está disponible. El porcentaje de batería se sigue transmitiendo dentro de la trama anterior por compatibilidad, pero no se muestra como campo de zona.

## Placa y radio

Los sketches asumen ESP32 original con Bluetooth Classic (por ejemplo ESP32-WROOM) y transceptor XL1276 de 915 MHz:

| XL1276 | ESP32 |
| --- | ---: |
| NSS / CS | GPIO 5 |
| RESET | GPIO 14 |
| DIO0 | GPIO 26 |
| SCK / MOSI / MISO | SPI hardware de la placa (ESP32 DevKit: 18 / 23 / 19) |
| VCC / GND | 3.3 V / GND |

Ambos sketches comparten 915 MHz, SF9, BW 125 kHz, CR 4/5 y CRC. Confirma el pinout de tus placas antes de alimentar. No conectes el módulo LoRa a 5 V.

### Cargar firmware

1. Instala Arduino IDE, el core Espressif `esp32` y la librería **LoRa** de Sandeep Mistry.
2. Abre `MALLASOS/firmware/nodo_a/nodo_a.ino`, elige la placa ESP32 original, puerto y carga a la placa A.
3. Repite con `MALLASOS/firmware/nodo_b/nodo_b.ino` en la placa B.
4. Monitor Serie de A a 115200: `Nodo A listo: SPP NODO-A-UPT + LoRa 915 MHz`.
5. Monitor Serie de B a 115200: `Nodo B listo: escuchando MALLA-SOS en 915 MHz`.

Nodo A requiere ESP32 original: Bluetooth Classic SPP no está disponible en ESP32-S2/S3/C3/C6 usando el core Arduino estándar.

## Emparejar Android

1. Instala `builds/MALLA-SOS-chat-debug.apk` y concede los permisos solicitados.
2. Elige **Vecino** para pedir ayuda y llevar mensajes. En este modo la app no usa LoRa.
3. Para **Rescatista**, activa Bluetooth y empareja **NODO-A-UPT** en Ajustes; después elige ese modo. Si el nodo se apaga, el rol se conserva y la app intenta reconectar. Una instalación ya configurada puede cambiar el modo desde Inicio.
4. El vecino crea el SOS; queda en la cola Wi-Fi Direct. No se envía automáticamente al hospital.
5. El rescatista abre el **Panel del Rescatista**, elige un SOS y pulsa **Enviar al hospital por LoRa**. También puede abrir un SOS propio desde **Mis mensajes**. El envío se reintenta mientras la app esté activa hasta que Nodo B confirme que lo guardó.
6. En el detalle, el rescatista puede solicitar **Vamos en camino** y luego **Atendido**. Estos cambios se reintentan y se muestran como pendientes hasta que el hospital los confirme. Un caso no enviado a LoRa puede marcarse atendido solo localmente.
7. El vecino o rescatista abre el detalle del SOS y escribe en **Chat de este SOS**. La malla Wi‑Fi Direct lleva el mensaje al rescatista; si este seleccionó el SOS para LoRa, la app encola el chat hacia Nodo B. En el dashboard, abre **Chat** en la tarjeta de ese mismo caso y responde.

El puente busca un dispositivo emparejado cuyo nombre contenga `NODO-A-UPT`. Si todavía no está emparejado, hazlo en Ajustes de Android y vuelve a Inicio.

Si Inicio indica que falta permiso, habilita **Dispositivos cercanos** para MALLA-SOS en los ajustes de la aplicación. Si no aparece el dispositivo, comprueba que la placa sea un ESP32 original y que el Monitor Serie muestre `Nodo A listo`; revisa la alimentación y el cableado LoRa si informa un error. Si ya estaba emparejado pero no conecta, elimina el emparejamiento y vuelve a emparejarlo. Cierra cualquier otra aplicación que esté usando la conexión Bluetooth del nodo.

`TX` solo indica que Nodo A transmitió; `STO` indica que Nodo B guardó el SOS. El estado Wi-Fi **Recibido** significa que llegó a un rescatista, no que la emergencia esté atendida. Las respuestas del hospital se ven en el teléfono del rescatista como **En tránsito** y **Atendido**, y no se confunden con la entrega Wi-Fi.

Los paquetes LoRa admiten hasta 255 bytes incluyendo cabecera. Los textos con tildes o emojis ocupan más bytes; si la app indica que el SOS es demasiado largo para LoRa, reduce el código de zona o el mensaje y vuelve a crearlo.

## Iniciar el dashboard

1. Conecta Nodo B por USB y cierra el Monitor Serie del Arduino IDE para liberar COM.
2. Abre `dashboard-sos/iniciar.bat`. Al primer uso instala dependencias y abre `http://localhost:8080`.
3. En la página, elige el puerto COM de Nodo B si no se conectó solo.
4. Envía SOS desde el teléfono. Debe aparecer en Pendientes con zona, personas, tipo y GPS si llegó.
5. En la tarjeta pulsa **Vamos en camino**. En el teléfono del rescatista, abre el SOS: debe mostrar **En tránsito**.
6. En la página pulsa **Marcar atendido**. El teléfono debe mostrar **Atendido**. La página indica **Teléfono confirmó recepción** solo después de recibir el comprobante del teléfono. También puedes iniciar esos cambios desde el detalle de la app del rescatista.

Para este flujo es obligatorio instalar la nueva APK, cargar los sketches actualizados **en ambos nodos** y reiniciar el servidor del dashboard. La página se actualiza por MQTT mientras el servidor funciona; al volver a abrirla recupera el historial. El servidor reintenta cada 10 segundos las respuestas no confirmadas. La app y Nodo A deben estar conectados para recibirlas. Se envía el estado más reciente: si se marca atendido antes de que llegue «En camino», puede llegar directamente «Atendido». Los estados ya aceptados en el historial anterior se reenvían porque no existe constancia de recepción.

Con esta actualización, carga nuevamente el firmware de Nodo B y reinicia el dashboard. Al recibir un SOS o chat, Nodo B lo envía por USB sin esperar el siguiente turno de retransmisión, y la página puede mostrarlo mientras se guarda. **«Guardado pendiente» no significa que ya esté guardado**: las acciones sobre un SOS esperan al guardado. Si falla el disco, la central avisa y el nodo vuelve a intentarlo; el servidor solo confirma `SAVED` después de guardar. La rapidez depende de la conexión, el tráfico y los reintentos; si el nodo estaba desconectado, su cola se recupera por turnos.

**Nodo B sin computadora:** necesita alimentación propia constante para recibir por LoRa. Guarda hasta 32 eventos pendientes (SOS o cambios) en memoria no volátil; el límite real puede ser menor si se llena la memoria flash. Al arrancar el servidor, retransmite por USB hasta que este confirme el guardado en su historial, y entonces libera cada espacio. Si la cola o la memoria se llenan, avisa al Nodo A y no confirma el nuevo SOS; el teléfono lo sigue reintentando. Si Nodo B no tiene alimentación, no puede recibir mensajes. La página sigue necesitando la computadora y el servidor: el ESP32 no sirve la página web.

El estado de central es independiente de la cola Wi-Fi Direct y se guarda en el teléfono del rescatista conectado a Nodo A. **Los estados En tránsito y Atendido no se propagan a los demás teléfonos por Wi-Fi Direct; los mensajes del chat sí usan la malla.** Una confirmación indica recepción de un estado introducido por un operador, no garantiza que la ayuda física haya llegado. Esta versión no está validada con los teléfonos y radios físicos; no usar como única vía de emergencia.

### Alcances del chat

- Los mensajes se agrupan por el ID del SOS y admiten hasta **160 bytes UTF-8**; tildes y emojis pueden ocupar varios bytes. El rescatista debe haber seleccionado el SOS para enviarlo a la central.
- El mensaje del hospital se reintenta hasta que el teléfono conectado a Nodo A lo guarda; esto **no confirma** que el vecino lo haya recibido o leído. Después, la malla intenta llevarlo al teléfono que creó el SOS, con el tiempo de vida y los saltos indicados en la trama (por defecto 24 horas y 5 saltos). Las desconexiones o el vencimiento pueden impedir la entrega.
- La cola de Nodo B comparte sus 32 espacios entre SOS, chats y cambios de estado; si se llena, los mensajes permanecen pendientes en el teléfono. El dashboard necesita estar funcionando para enviar respuestas.
- El chat no está cifrado ni autenticado: quienes tengan acceso a la radio o red pueden leer o suplantar mensajes. No enviar información sensible ni depender de este sistema como única vía de emergencia.
- `dashboard-sos/datos/historial.json` contiene los casos, chats y los identificadores del hospital. Se conserva sin borrado automático: vigila el espacio y haz copias privadas. No lo compartas con tus compañeros; no lo reinicies ni reemplaces con una copia antigua mientras existan teléfonos con chats previos, porque podrían repetirse identificadores.

Otras pantallas de la misma red local abren la IP que imprime el servidor en puerto 8080. No hace falta Internet tras instalar dependencias.

## Recompilar APK aquí

`android-sdk-local/` tiene la plataforma API 37 que requieren las versiones AndroidX del proyecto. `.gradle-cache/` y `.android-local/` guardan las cachés locales; `MALLASOS/local.properties` apunta al SDK local. Se compiló con el JDK incluido en Android Studio (`C:\Program Files\Android\Android Studio\jbr`).

En una copia para otra computadora esos SDK, cachés y `local.properties` no se incluyen: instala Android Studio, configura allí el SDK API 37 y usa el JDK de Android Studio. Una APK recompilada con otra clave no puede actualizar la instalación anterior; desinstalarla borra los datos locales. No compartas la clave de firma privada.

PowerShell desde `MALLASOS/`:

```powershell
$env:JAVA_HOME='C:\Program Files\Android\Android Studio\jbr'
$env:PATH="$env:JAVA_HOME\bin;$env:PATH"
$env:GRADLE_USER_HOME='..\.gradle-cache'
$env:ANDROID_USER_HOME='..\.android-local'
.\gradlew.bat :app:assembleDebug
```

Ejecuta también `.\gradlew.bat :app:testDebugUnitTest` y, desde `dashboard-sos`, `npm test`.

## Trama de extremo a extremo

- Android → Bluetooth: ASCII `PKT,<hex de trama MALLA-SOS>\n`.
- Nodo A → LoRa: bytes binarios de la trama, sin envoltura.
- Nodo B → USB: `MSG,<hex>,<RSSI>,<SNR>\n`.
- Dashboard → USB → Nodo B → LoRa: `ACK,<ID de 12 hex>\n`.
- Dashboard → USB → Nodo B → LoRa: `DONE,<ID>\n` cuando se marca atendido.
- Nodo A → Bluetooth: `ACK,<ID>` o `DONE,<ID>`.
- Android → Bluetooth → Nodo A → LoRa → Nodo B → USB: `RCV,ACK,<ID>` o `RCV,DONE,<ID>`, después de guardar el estado del SOS que conserva el rescatista.
- Nodo B → Nodo A → Android: `STO,<ID>` cuando ha guardado un SOS; `FULL,<ID>` si no puede guardarlo.
- Android → Nodo A → Nodo B: `SET,ACK,<ID>` o `SET,DONE,<ID>`; Nodo B los guarda y los presenta por USB como `UPD,ACK,<ID>` o `UPD,DONE,<ID>`.
- Dashboard → Nodo B por USB: `SAVED,M<ID>`, `SAVED,A<ID>` o `SAVED,D<ID>` solo después de guardar el SOS o estado correspondiente; Nodo B borra ese evento de su cola.
- Los chats de teléfono usan la misma vía `PKT`/`MSG`/`STO`/`SAVED,M` que el SOS. Las respuestas del hospital viajan como `CHT,<hex>` por USB, bytes binarios por LoRa y `CHT,<hex>` por Bluetooth. Tras guardarlas, la app envía `RCVCHAT,<ID>`; la central las reintenta hasta recibirlo.

## Para modificar los paquetes

Los nodos transportan tramas **versión 1**: cabecera fija de 19 bytes, contenido y longitud coherente, máximo 255 bytes en total. El identificador de 12 dígitos hex (origen de 4 bytes + secuencia de 2 bytes) debe ser único. Nodo B usa ese ID para deduplicar y confirmar su cola. No se debe cambiar la versión, la posición del ID ni la cabecera sin cambiar también los dos firmwares.

- Cabecera y tipos Android: `MALLASOS/app/src/main/java/pe/upt/mallasos/codec/MessageCodec.kt`.
- Campos de SOS y chat Android: `MALLASOS/app/src/main/java/pe/upt/mallasos/codec/PayloadCodec.kt`.
- Lectura y creación de paquetes del dashboard: `dashboard-sos/mensaje.js`. La interpretación debe coincidir byte por byte con Android.
- Tipo `7` (chat): contenido = 6 bytes del ID del SOS (origen y secuencia, big-endian), 1 byte de longitud y texto UTF-8 de 1 a 160 bytes. Las respuestas del hospital usan origen reservado `00000000` y una secuencia persistida indirectamente en el historial; como máximo hay 65536 IDs de respuesta por historial.
- Si agregan o mueven campos **dentro del contenido**, actualicen el codificador y decodificador de ambos extremos, sus pruebas y todas las APK. Los ESP32 no necesitan conocer esos campos. Un tipo nuevo también requiere que app y servidor lo reconozcan y lo confirmen; de lo contrario puede llenar la cola de Nodo B.
- Validen con `npm test` y `gradlew.bat :app:testDebugUnitTest`, después compilen y prueben con ambos nodos y al menos dos teléfonos. Los cambios incompatibles requieren migración o una versión nueva coordinada.

Los manuales describen el formato serial del dashboard y el flujo de confirmación. El manual del dashboard usa SX1278/433 MHz como ejemplo; esta integración usa el XL1276 915 MHz que indicaste. Los dos radios deben coincidir en frecuencia y parámetros.

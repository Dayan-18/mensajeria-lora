# MALLA-SOS: paquete para el equipo

Este directorio es una copia independiente para compartir o subir a GitHub.
No se deben compartir historiales reales, claves de firma, SDK local ni dependencias instaladas. Las dependencias se instalan localmente y están ignoradas por Git.

- `MALLASOS/`: proyecto Android, pruebas y firmware de los dos ESP32.
- `dashboard-sos/`: servidor, página y pruebas del hospital.
- `builds/MALLA-SOS-chat-debug.apk`: APK de prueba compilada.
- `README-INTEGRACION.md`: cableado, uso, chat y definición de paquetes.

## Primeros pasos

1. Android: abre `MALLASOS` en Android Studio, instala la plataforma SDK 37 y usa el JDK de Android Studio. Ejecuta `gradlew.bat :app:assembleDebug :app:testDebugUnitTest` en Windows.
2. Dashboard: instala Node.js 20 o superior y abre `dashboard-sos/iniciar.bat`; este instala o repara las dependencias si faltan. También puedes ejecutar `npm install`, `npm test` y `npm start` desde `dashboard-sos`; abre `http://localhost:8080`.
3. ESP32: instala el core ESP32 y la biblioteca LoRa de Sandeep Mistry en Arduino IDE. Carga `MALLASOS/firmware/nodo_a/nodo_a.ino` en A y `MALLASOS/firmware/nodo_b/nodo_b.ino` en B. Revisa antes el cableado de la guía.
4. Instala la APK actualizada en todos los teléfonos que participarán. Empareja Nodo A en el teléfono del rescatista, selecciona el SOS para enviarlo y usa el chat de ese caso.

La APK incluida tiene firma de depuración. Una APK recompilada con otra clave no puede actualizarla directamente; desinstalar la app borra sus datos locales. No suban claves privadas.

## Cambiar datos de los paquetes

Los formatos se declaran en `MALLASOS/app/src/main/java/pe/upt/mallasos/codec/MessageCodec.kt`, `PayloadCodec.kt` y `dashboard-sos/mensaje.js`. La sección **Para modificar los paquetes** de `README-INTEGRACION.md` explica la cabecera fija y qué se puede cambiar sin tocar los ESP32. Actualicen y prueben simultáneamente app y dashboard.

La carpeta `MALLASOS/memoria` contiene documentación histórica; ante contradicciones prevalecen el código y `README-INTEGRACION.md`.

## Antes de compartir

Revisen los archivos que vayan a publicar. No añadan `dashboard-sos/datos`, claves de firma, contraseñas ni datos reales. El historial conserva identificadores de chat: perderlo o restaurar una copia antigua puede causar conflictos con teléfonos ya usados.

**Importante:** el chat no está cifrado ni autenticado. La compilación y las simulaciones no sustituyen pruebas con ambos ESP32 y los teléfonos reales. No usar como única vía de emergencia.

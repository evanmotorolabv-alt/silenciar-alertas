# Silenciar Alertas — mod de Geode para Geometry Dash

Cuando llegas a cierto % de un nivel, silencia **en tu PC** los programas que reproducen las alertas del stream. Cuando mueres y empiezas desde cero (o pasas el nivel, o sales), vuelven a sonar.

- Hecho para **Geode v6.1.0** y **Geometry Dash 2.2091**, solo **Windows**.
- Tus viewers siguen escuchando las alertas: solo se silencia lo que suena en tus audífonos o bocinas.

---

## 1. Compilarlo (sacar el archivo `.geode`)

### Opción A — con GitHub (no hay que instalar nada)

1. Entra a https://github.com con tu cuenta y crea un repositorio nuevo (puede ser privado), por ejemplo `silenciar-alertas`.
2. En el repositorio: **Add file → Upload files** y arrastra **todo el contenido** de esta carpeta (`src`, `mod.json`, `CMakeLists.txt`, `logo.png`, etc.). Dale a **Commit changes**.
3. Revisa que exista el archivo `.github/workflows/build.yml`. Si el navegador no subió la carpeta `.github` (a veces pasa porque empieza con punto), créalo a mano: **Add file → Create new file**, ponle de nombre `.github/workflows/build.yml` y pega lo que trae ese archivo.
4. Ve a la pestaña **Actions**. Se va a ejecutar "Compilar mod" (tarda unos minutos). Si no arrancó solo, elige "Compilar mod" y dale a **Run workflow**.
5. Cuando salga la palomita verde, entra a esa ejecución y abajo, en **Artifacts**, descarga `silenciar-alertas`. Es un `.zip`; adentro está `dario.silenciar-alertas.geode`.

### Opción B — en tu PC

Necesitas Visual Studio 2022 (o Build Tools) con "Desarrollo para el escritorio con C++", CMake y el **Geode CLI**. Sigue la guía oficial: https://docs.geode-sdk.org/getting-started/ (instala el SDK con `geode sdk install` y `geode sdk install-binaries`). Luego, dentro de esta carpeta:

```
geode build
```

El `.geode` queda en la carpeta `build`.

## 2. Instalarlo

1. En Steam: clic derecho a Geometry Dash → **Administrar → Ver archivos locales**.
2. Copia `dario.silenciar-alertas.geode` en la carpeta `geode/mods`.
3. Abre el juego. Usa **Node IDs** (`geode.node-ids`); casi siempre ya lo tienes, y si no, Geode te ofrece instalarlo.

## 3. Configurarlo

En Geode → Silenciar Alertas → ajustes:

| Ajuste | Qué hace |
|---|---|
| **Silenciar a partir del %** | El % general (por defecto 50). |
| **Programas a silenciar** | Los `.exe` separados por comas. Por defecto: `obs64.exe, Streamlabs OBS.exe, Streamlabs Desktop.exe`. |
| **También en modo práctica** | Apagado = en práctica nunca se silencia. |
| **Indicador en pantalla** | Texto pequeño "Alertas en silencio" abajo a la izquierda (también sale en el stream si capturas el juego). |
| **Botón en el menú de pausa** | Para ponerle a cada nivel su propio %. |

**% por nivel:** pausa el juego y toca el botón nuevo de la derecha. Puedes subir/bajar el %, usar **"Donde voy"** (el % en el que pausaste), volver al **Global**, y darle a **Guardar**.

### ¿Qué programas pongo en la lista?

Pon una alerta de prueba y abre el **Mezclador de volumen** de Windows (clic derecho al ícono de la bocina → Mezclador de volumen). El programa cuya barra se mueve es el que suena. Su nombre exacto de `.exe` lo ves en el **Administrador de tareas → Detalles**.

- Streamlabs Desktop / OBS con "Monitorear y salida": `obs64.exe` (ya viene en la lista).
- Alertas abiertas en el navegador (Twitch, YouTube, Streamlabs en una pestaña): `chrome.exe`, `msedge.exe`, `firefox.exe` u `opera.exe`. Ojo: eso silencia **todo** el navegador mientras dura el intento (por ejemplo, la música de YouTube).
- Discord: `Discord.exe`.

## Cómo funciona

- Al llegar al %, el mod silencia esos programas en el mezclador de volumen de Windows (desde un hilo aparte, para que el juego no dé tirones justo en la parte difícil).
- Mientras está silenciado, revisa cada ~1.5 s por si alguno de esos programas abre audio nuevo.
- Las alertas vuelven a sonar cuando: mueres y reinicias, reinicias a mano, pasas el nivel, sales del nivel, apagas el mod o cierras el juego.
- Si algo ya estaba silenciado por ti antes, el mod no lo toca.
- Si el juego crashea con algo silenciado, al volver a abrirlo devuelve el sonido. Mientras tanto, puedes activarlo a mano en el mezclador de volumen.
- Los niveles de plataforma no tienen %, así que ahí no hace nada.

## Nota sobre el índice de Geode

Este mod se escribió con ayuda de IA. Úsalo y compártelo con quien quieras, pero el índice oficial de Geode no acepta mods hechos principal o totalmente con IA, así que no se puede publicar ahí tal cual.

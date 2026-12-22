# Effects Random — by JeyB

Plugin de efectos de voz que se dibujan sobre la onda. VST3 (Windows y macOS), AU (macOS) y aplicación independiente.

## Conseguir el plugin con GitHub
1. Crea en github.com/new un repositorio **público** y vacío llamado `EffectsRandom`.
2. Pulsa **uploading an existing file**, arrastra **lo que hay dentro** de esta carpeta y pulsa **Commit changes**.
3. Si no ves la carpeta `.github` en el repositorio: **Add file → Create new file**, nombre `.github/workflows/build.yml`, y pega el contenido de `build.yml`.
4. En **Actions**, espera al ✔ verde y descarga **EffectsRandom-Windows-VST3** (abajo, en *Artifacts*).

## Instalar
- **Windows:** copia `Effects Random.vst3` a `C:\Program Files\Common Files\VST3`.
- **macOS:** el `.vst3` a `~/Library/Audio/Plug-Ins/VST3` y el `.component` a `~/Library/Audio/Plug-Ins/Components`. Si macOS lo bloquea: `xattr -dr com.apple.quarantine "ruta del plugin"`.
- **FL Studio:** Options → Manage plugins → Find installed plugins.

## Usar
1. Pon el plugin en el canal del Mixer de la voz.
2. Pulsa **LISTEN** y dale al play. Al parar, aparece la onda. También puedes soltar un archivo de audio.
3. Elige un efecto abajo y dibuja encima de la palabra.
4. Con **LIVE** encendido lo oyes mientras suena la canción. **PLAY** lo reproduce sin el DAW.
5. Arrastra **TO DAW** a la playlist. En **MORE** eliges si exporta toda la voz, solo los efectos o una zona.

Atajos: rueda = desplazarse · Ctrl + rueda = zoom · Supr = borrar zona · Ctrl+Z = deshacer · Alt + arrastrar = duplicar · clic derecho en zona = formas · clic derecho en SNAP y RANDOM = opciones · doble clic en un mando = valor inicial · Shift = ajuste fino.

La captura dura como máximo 5 minutos. Si cambias algo antes del plugin (afinación, compresión...), vuelve a capturar.

## Compilar en tu ordenador
```
cmake -B build
cmake --build build --config Release
```

## Licencias
Usa JUCE 8 (AGPLv3 o licencia comercial de JUCE: revísala antes de vender el plugin) y la fuente Montserrat (SIL OFL, en `Resources`).

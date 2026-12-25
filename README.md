# Cass Engine 3

Motor 2D sobre Vulkan 1.4 y GLFW, organizado con módulos de C++23. El código de
juego importa explícitamente los módulos públicos que usa (no hay un módulo
umbrella) y declara sus recursos y sistemas como valores.

![La demo con mapa, física, coati animado y UI declarativa](docs/screenshot.png)

## Ejemplo

```cpp
#include <chrono>
import cass.engine.graphics.animated_sprite;
import cass.engine.graphics.render;
import cass.engine.graphics.tilemap2d;
import cass.engine.graphics.vulkan.texture;
import cass.engine.physics;
import cass.engine.ui;

using namespace cass::engine;
using namespace std::chrono_literals;

enum class Tile { Ground = 1 };
enum class Layer { Ground = 1 };
enum class Animation { Idle, Walk };

PhysicsWorld2D physics{.pixelsPerMeter = 80.0f, .gravityY = -9.81f};

TileMap2D map{
  "assets/spritesheet.png", /*tileSize=*/32.0f,
  {.sourceCell = 16, .texture = {.filter = TextureFilter::Nearest}}
};
map.defineNineSlice(Tile::Ground, {16, 17, 18, 32, 33, 34, 48, 49, 50});
map.addLayer(Layer::Ground, {.z = -20.0f});
map.useLayer(Layer::Ground);
map.addNineSliceRect(Tile::Ground, {-240, 168, 480, 96}, /*baseCell=*/16);
physics.addStaticBoxes(map.colliders(Tile::Ground));

AnimatedSprite coati{
  "assets/coati.png", {.frame = {16, 16}}
};
coati.addAnimation(Animation::Idle, {.frames = {0}, .frameDuration = 180ms});
coati.addAnimation(
  Animation::Walk, {.frames = {0, 1, 2, 3}, .frameDuration = 180ms}
);
coati.play(Animation::Walk);

physics.addCircle(
  {.position = {1.2f, 3.5f}, .radius = 0.5f, .restitution = 0.6f}
);
physics.step(dt);
coati.update(dt);

Render::World(camera, [&] {
  map.draw();
  Render::AnimatedSprite(
    coati, {coatiX, coatiFeetY}, {.size = {80, 80}, .flipX = flip}
  );
  if (showDebug) {
    physics.drawDebug();
  }
});

UI::Column({.padding = 16.0f}, [&] {
  UI::Text("Cass Engine 2D");
  UI::Text("Physics: {} bodies", physics.bodyCount());
});
```

`AnimatedSprite` posee la hoja, las animaciones y su reloj, pero no dibuja.
`Render::AnimatedSprite` toma una muestra del estado actual y la dibuja; la
posición es el ancla de los pies (centro inferior) por defecto.

## Unidades y coordenadas

- Render, mapas, cámara y UI usan píxeles; Y apunta hacia abajo.
- La física usa metros, m/s, m/s², radianes, kilogramos y newtons; Y apunta
  hacia arriba. La gravedad negativa cae hacia abajo.
- `pixelsPerMeter` sólo convierte en las fronteras: `toPixels`, `toMeters`,
  `drawDebug` y `addStaticBoxes`. Un `PixelBox` se convierte al entrar en la
  física; las posiciones y velocidades físicas no se escalan otra vez.
- `dt` se expresa en segundos. Las duraciones de animación usan
  `std::chrono::milliseconds`, por ejemplo `180ms`.

## UI

La UI es una capa propia, declarativa y sin widgets retenidos: los callbacks
describen el árbol de cada cuadro y el estado sigue siendo de la aplicación.
`Column` es el contenedor vertical y acepta fondo, borde, padding y radio. La
API incluye `Text`, `Row`, `Column` y `Spacer`, con tema, gap, alineación y
tamaños `UI::Hug`, `UI::Fill` o `UI::Fixed(px)`. Se renderiza en un pase de
pantalla posterior al mundo y no hereda su cámara ni su clip.

Esta primera versión no incluye botones, entrada de texto, foco ni scroll. No
se ha añadido ninguna biblioteca de UI externa.

## Recursos y audio

`Texture2D`, `Font2D`, `AnimatedSprite` y `TileMap2D` se construyen desde su
ruta. Los valores que comparten imagen comparten también su recurso interno.
No se llaman `Initialize`, `Shutdown` ni funciones globales de carga gráfica.

`Font2D::systemDefault()` localiza y añade automáticamente la fuente de emojis
de color del sistema. Para una fuente propia, se registra un fallback con
`font.addFallback(Font2D{"ruta/al/emoji.ttf"})`; la UI lo usará al encontrar
codepoints ausentes en la fuente principal.

`AudioManager` se mantiene tal como estaba: canales tipados, `LoadSound`,
`Play`, volumen, tono, bucle y espacialización. `Application` sigue siendo quien
lo inicializa y lo cierra.

## Módulos y build

El código de juego importa explícitamente los módulos públicos que necesita,
por ejemplo `cass.engine.graphics.tilemap2d`, `cass.engine.physics` o
`cass.engine.ui`; no existe un módulo umbrella `cass.engine`. Las interfaces
públicas viven en `engine/src`, agrupadas por física, gráficos, UI, audio y
aplicación. Los detalles del renderer Vulkan y del backend físico no forman
parte de la superficie pública.

Requisitos: CMake 3.28+, Ninja, Clang con `clang-scan-deps` y Vulkan 1.4.

```powershell
cmake --preset clang-debug
cmake --build --preset clang-debug
ctest --test-dir build/clang-debug --output-on-failure
```

### clangd

`clangd` lee `build/clang-debug/compile_commands.json`, la misma base que genera
la configuración y compilación anteriores. Configura y compila el proyecto antes
de abrirlo en el editor.

El proyecto usa módulos C++23, así que en VS Code la extensión de clangd debe
iniciarse con `--experimental-modules-support` (ya está indicado en
`.vscode/settings.json`). Con esa opción clangd construye y guarda sus propios
PCM en `build/clang-debug/.cache/clangd/modules`, independientes de los que
genera el build. La primera apertura tarda más mientras crea esa caché; después
se reutiliza y se regenera cuando cambian las interfaces.

El clangd que use el editor debe ser compatible con los módulos; si se usa otro
editor, hay que pasarle también `--experimental-modules-support`.

La demo se ejecuta desde `build/clang-debug/app` para que encuentre `assets`.
El benchmark de física se construye con el objetivo `physics_benchmark`; debe
usarse una configuración Release para comparar cifras:

```powershell
cmake --preset clang-release
cmake --build --preset clang-release --target physics_benchmark
.\build\clang-release\tests\physics_benchmark.exe
```

El benchmark mide 577 cuerpos durante 600 pasos en Release; el resultado incluye
la máquina y debe compararse con otro resultado del mismo equipo.

Medición de referencia en un Intel Core i7-9700 con `clang-release`:
**3,73 ms/cuadro** (2236,99 ms para 600 pasos). No es una promesa de FPS para
otras escenas ni equipos. `physics_allocation_tests` comprueba, además, que
`PhysicsWorld2D::step` no reserva memoria después de calentar el mundo.

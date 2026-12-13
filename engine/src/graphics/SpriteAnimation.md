# Animaciones de sprites

`SpriteAnimator<Animations>` está parametrizado por un `enum class` que declara
las animaciones de ese animador, igual que los canales de audio de
`AudioManager`. Los rectángulos de origen se expresan en píxeles.

```cpp
// El enum declara las animaciones; no necesita tipo subyacente.
enum class DiablitoAnimation {
  IdleFront,
  IdleRight,
  IdleUp,
  WalkFront,
  WalkRight,
  WalkUp,
};

SpriteAnimator<DiablitoAnimation> animator(spritesheet, {
  .frameWidth = 16,
  .frameHeight = 16,
  .spacingX = 1,
  .spacingY = 1,
});

// Cada valor del enum recibe sus frames.
animator.addAnimation(DiablitoAnimation::WalkFront, {
  .frames = {
    {.index = 0, .durationMs = 100},
    {.index = 1, .durationMs = 100},
    {.index = 2, .durationMs = 100},
    {.index = 3, .durationMs = 100},
  },
});
animator.addAnimation(DiablitoAnimation::WalkUp, {
  .frames = {
    {.index = 4, .durationMs = 80},
    {.index = 5, .durationMs = 140},
  },
  .loop = false,
});

animator.play(DiablitoAnimation::WalkFront);
animator.update(deltaTime); // deltaTime en segundos
animator.play(DiablitoAnimation::WalkUp, 120); // fundido de 120 ms
animator.draw({.position = position, .size = {64, 64}});
```

## Qué se valida en tiempo de compilación

- `play` y `addAnimation` solo aceptan valores del enum del animador: un valor
  de otro enum, o un entero suelto, no compila.
- `auto current = DiablitoAnimation::IdleFront;` funciona directamente; el
  tipo `SpriteAnimator<...>` deduce el enum y no hace falta ningún handle.

## Reglas en ejecución

- Cada frame se define con un índice de celda y una duración en milisegundos.
  Los índices recorren la rejilla de izquierda a derecha y de arriba abajo.
- Una animación sin bucle conserva su último frame al terminar.
- `addAnimation` registra o reemplaza la animación de ese valor del enum.
- `play` lanza `std::out_of_range` si la animación aún no se registró.
- `draw` usa la textura del animador y respeta las demás propiedades del sprite.
- `currentAnimation()` devuelve `std::optional<Animations>`.
- El tamaño de la textura se obtiene automáticamente. Configura una sola vez
  `SpriteSheetGrid` al crear el animador; todas sus animaciones usarán ese mismo
  tamaño de celda, margen y separación.

## Heredar el animador

Un tipo derivado fija el enum en su constructor:

```cpp
enum class CharacterAnimation { Idle, Walk, Jump };

class Character : public SpriteAnimator<CharacterAnimation> {
public:
  Character(TextureHandle sheet)
      : SpriteAnimator<CharacterAnimation>(sheet, {.frameWidth = 16, .frameHeight = 16}) {
    addAnimation(CharacterAnimation::Idle, {.frames = {{0, 180}, {1, 180}}});
    addAnimation(CharacterAnimation::Walk, {.frames = {{2, 100}, {3, 100}}});
    addAnimation(CharacterAnimation::Jump, {
      .frames = {{4, 80}, {5, 140}},
      .loop = false,
    });
    play(CharacterAnimation::Idle);
  }
};
```

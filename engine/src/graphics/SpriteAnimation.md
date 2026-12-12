# Animaciones de sprites

`SpriteAnimator` reproduce animaciones desde una textura y permite cambiar entre
ellas con un fundido. Los rectángulos de origen se expresan en píxeles.

```cpp
SpriteAnimator animator(spritesheet, {
  .frameWidth = 16,
  .frameHeight = 16,
  .spacingX = 1,
  .spacingY = 1,
});
AnimationId walk = animator.addAnimation({
  .frames = {
    {.index = 0, .durationMs = 100},
    {.index = 1, .durationMs = 100},
    {.index = 2, .durationMs = 100},
    {.index = 3, .durationMs = 100},
  },
});
AnimationId jump = animator.addAnimation({
  .frames = {
    {.index = 4, .durationMs = 80},
    {.index = 5, .durationMs = 140},
  },
  .loop = false,
});

animator.play(walk);
animator.update(deltaTime); // deltaTime en segundos
animator.play(jump, 120); // fundido de 120 ms
animator.draw({.position = position, .size = {64, 64}});
```

Cada frame se define con un índice de celda y una duración en milisegundos. Los
índices recorren la rejilla de izquierda a derecha y de arriba abajo. Una
animación sin bucle conserva su último frame al terminar.
`draw` usa la textura del animador y respeta las demás propiedades del sprite.
`addAnimation` devuelve un `AnimationId` opaco que se usa con `play`; no hace
falta asignar nombres de texto ni son válidos IDs no registrados.
El tamaño de la textura se obtiene automáticamente. Configura una sola vez
`SpriteSheetGrid` al crear el animador; todas sus animaciones usarán ese mismo
tamaño de celda, margen y separación.

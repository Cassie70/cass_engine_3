# Level2D

`Level2D<TileId, LayerId>` es la única fuente de verdad de la geometría
estática del nivel. Se expresa en píxeles del mundo de render, con el origen
arriba a la izquierda y Y hacia abajo. Conocer un tile no implica que colisione:
las colocaciones y los sólidos son resultados distintos y explícitos.

```cpp
import cass.engine.world.level2d;

using WorldLevel = Level2D<WorldTile, WorldLayer>;

WorldLevel level;
level.addLayer(WorldLayer::Ground);
level.addLayer(WorldLayer::Props);
level.useLayer(WorldLayer::Ground);
level.addSolid(WorldTile::Ground, {-240, 168, 480, 96});
level.addSolid({440, 240, 40, 40}); // colisión sin visual

level.useLayer(WorldLayer::Props);
level.add(WorldTile::Flower, {x, y}); // visual sin colisión
level.addRect(WorldTile::Panel, {x, y, width, height}); // rect sin colisión
```

`addSolid(tile, rect)` registra una colocación `Rect` y el mismo rectángulo en
`solids()`. `useLayer` es obligatorio antes de agregar cualquier colocación.
Los ids de tiles y capas son enums no negativos; el id de tile cero está
reservado para celdas vacías.

## Consumidores

- `TileMap2D` aporta la apariencia: define catálogo, nine-slice y z de cada
  capa, y materializa `level.placements()` con `map.useLevel(level)`. No recibe
  los sólidos.
- `PhysicsWorld2D` recibe únicamente `level.solids()` con
  `addStaticBoxes`, donde se hace la conversión de píxeles a metros.
- Un controlador de personaje puede consultar los mismos sólidos para
  soporte, aterrizaje u otras consultas, sin mantener otra lista de
  plataformas.

El nivel no importa el tilemap, el renderer ni la física. Tanto `placements()`
como `solids()` son spans de sólo lectura sobre el nivel; sus consumidores
copian la instantánea que necesitan. Por eso, tras modificar un nivel hay que
volver a aplicarlo a los consumidores que corresponda. Para un nivel estático,
se construye una vez y se comparte entre todos ellos.

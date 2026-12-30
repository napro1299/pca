# Probabilistic Cellular Automata

PCA is a cellular automata that is random by nature. Unlike standard cellular 
automata which are deterministic by nature, PCA's are non-deterministic. PCA's
can be used to model things like forest fires and other real world phenomena.

In my simulation, my rulesets are based on forces, which mirror real Newtonian forces only they are probabilities. E.g. a cell with force vector (1.0, 0.0) has a 100% chance to move right. This makes creating rules trivial. 

Made with SDL3.

### Magnet World
2 types of cells, non-magnetic and magnetic. non-magnetic simply wander and aren't affected by external forces. Magnetic cells have 8 neighboring slots to be either attracted or repeled if there is a cell there. 

### Primordial Soup
An attempt to create a soup of emergent lifeforms. The sim is based on energy 
and characteristics 'genes'. Everything costs energy, as reflected in the real 
world. Movement, reproduction, and existing all require energy. A cell dies when
 it reaches 0 energy or approaches its determined lifespan. Cells can reproduce and inherit
 genes with a random mutation chance, enabling evolution. As is with PCA, all actions 
 are goverened by probabilities, meaning a cell has a certain chance to:
- reproduce with a neighboring cell
- consume a food cell
- move

Organisms have a view distance that allows them to move towards food. The bigger the view distance the higher likelihood it is to find food.

## Build
Configure with:
```
cmake -S . -B build
```

Build with:
```
cmake --build build --config Debug # or Release
```

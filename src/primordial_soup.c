#include "sim.h"

#include <SDL3/SDL.h>

#include <stdio.h>

#define SUB_SAT(a, b)      ((a) > (b) ? ((a) - (b)) : 0)
#define ADD_SAT(a, b, max) ((a) < (max) - (b) ? ((a) + (b)) : (max))

#define FOOD_ENERY_AMOUNT   (16)
#define MUTATION_RATE       (0.05f)

#define AVG_LIFESPAN        (20000)
#define SPAWN_LIFESPAN_RANGE (10000)
#define AVG_INIT_ENERGY  (20)
#define INIT_ENERGY_RANGE (5)
#define AVG_INIT_ACTIVITY (0.6f)
#define AVG_INIT_MOVE_COST (1)
#define INIT_MOVE_COST_RANGE (2)
// add bmr cost variation
#define AVG_INIT_REPRODUCE_COST (5)
#define INIT_REPRODUCE_COST_RANGE (2)

#define EAT_CHANCE (0.8f)

#define MUTATE_BY_PERCENT(val, pct) ((val) * (0.95f + SDL_randf() * (pct * 2.0f)))

typedef struct {
    bool active;
    float fx, fy;
    bool is_food;
    uint64_t spawn_time;
    uint64_t lifespan;
    uint32_t energy;
    float activity;
    uint32_t move_cost;
    uint32_t bmr_cost;      // basal metabolic rate
    uint32_t reproduce_cost;
    float reproduce_chance;
    uint64_t last_reproduced;
    uint32_t view_distance;
} Cell;

typedef struct {
    SimulationState base;
    Cell *cells;
    float spawn_cell_density;
    uint32_t food_count;
    float spawn_food_density;     // % of active cells
    uint32_t food_max;
} PrimordialSoupSim;

static inline void mix_genes(Cell *a, Cell *b, Cell *dest)
{
    dest->active = true;
    dest->spawn_time = SDL_GetTicks();

    dest->lifespan = SDL_rand(2) == 0 ? a->lifespan : b->lifespan;
    dest->lifespan = MUTATE_BY_PERCENT((float) dest->lifespan, 0.05f);
    dest->energy = AVG_INIT_ENERGY;
    dest->activity = SDL_rand(2) == 0 ? a->activity : b->activity;
    dest->activity = MUTATE_BY_PERCENT(dest->activity, 0.05f);
    dest->move_cost = SDL_rand(2) == 0 ? a->move_cost : b->move_cost;
    dest->move_cost = MUTATE_BY_PERCENT((float) dest->move_cost, 0.05f);
    dest->bmr_cost = SDL_rand(2) == 0 ? a->bmr_cost : b->bmr_cost;
    dest->bmr_cost = MUTATE_BY_PERCENT((float) dest->bmr_cost, 0.05f);
    dest->reproduce_cost = SDL_rand(2) == 0 ? a->reproduce_cost : b->reproduce_cost;
    dest->reproduce_cost = MUTATE_BY_PERCENT((float) dest->reproduce_cost, 0.05f);
    dest->reproduce_chance = SDL_rand(2) == 0 ? a->reproduce_chance : b->reproduce_chance;
    dest->reproduce_chance = MUTATE_BY_PERCENT(dest->reproduce_chance, 0.05f);
    dest->view_distance = SDL_rand(2) == 0 ? a->view_distance : b->view_distance;
    dest->view_distance = MUTATE_BY_PERCENT((float) dest->view_distance, 0.05f);
    dest->view_distance = SDL_clamp(dest->view_distance, 0, 10);
}

static void spawn_food(PrimordialSoupSim *sim) 
{
    Cell *target = NULL;
    
    do {
        int x = SDL_rand(sim->base.grid_w);
        int y = SDL_rand(sim->base.grid_h);

        target = &idx(sim->cells, sim->base.grid_w, x, y);

        if (!target->active) {
            target->active = true;
            target->is_food = true;
            sim->food_count++;
            break;
        }
    } while (target->active);
}

static void spawn_organism_at(Cell *cell)
{
    cell->active = true;
    cell->spawn_time = SDL_GetTicks();
    cell->lifespan = SDL_rand(SPAWN_LIFESPAN_RANGE) + AVG_LIFESPAN;
    cell->energy = SDL_rand(INIT_ENERGY_RANGE) + AVG_INIT_ENERGY;
    cell->activity = 0.5f + SDL_randf() * 0.3f;
    cell->move_cost = SDL_clamp(SDL_rand(INIT_MOVE_COST_RANGE) + AVG_INIT_MOVE_COST, 0, INIT_MOVE_COST_RANGE + AVG_INIT_MOVE_COST);
    cell->bmr_cost = 1;
    cell->reproduce_cost = SDL_rand(INIT_REPRODUCE_COST_RANGE) + AVG_INIT_REPRODUCE_COST;
    cell->reproduce_chance = 0.2f + SDL_randf() * 0.2f;
    cell->last_reproduced = 0;
    cell->view_distance = 1;
}

static SimulationState *create(uint32_t w, uint32_t h)
{
    PrimordialSoupSim *p = calloc(1, sizeof(*p));
    p->base.grid_w = w;
    p->base.grid_h = h;
    p->base.tick_interval_ms = 100;
    p->base.pixels = calloc(w * h, sizeof(uint32_t));
    p->cells = calloc(w * h, sizeof(Cell));
    p->spawn_cell_density = 0.1f;
    p->food_count = 0;
    p->spawn_food_density = 0.9f;
    p->food_max = 0;

    // initialize grid with cells

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (SDL_randf() < p->spawn_cell_density) {
                Cell *cell = &idx(p->cells, w, x, y);

                // spawn food
                if (SDL_randf() < p->spawn_food_density) {
                    cell->active = true;
                    cell->spawn_time = SDL_GetTicks();
                    cell->is_food = true;
                    p->food_count++;
                    p->food_max++; // keep max food constant through simulation
                } else {
                    spawn_organism_at(cell);
                }
            }
        }
    }

    return (SimulationState *) p;
}

static void cell_die(Cell *cell)
{
    *cell = (Cell) {0};
}

static void update(SimulationState *sim, uint64_t tick)
{
    PrimordialSoupSim *p = (PrimordialSoupSim *) sim;

    uint32_t w = p->base.grid_w;
    uint32_t h = p->base.grid_h;

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            Cell *cell = &idx(p->cells, w, x, y);

            if (!cell->active || cell->is_food)
                continue;

            // existing costs energy
            cell->energy = SUB_SAT(cell->energy, cell->bmr_cost);

            if (SDL_GetTicks() - cell->spawn_time > cell->lifespan) {
                printf("expired\n");
                cell_die(cell);
                continue;
            }

            // do we want to have sex?
            int age = SDL_GetTicks() - cell->spawn_time;
            if (SDL_randf() < cell->reproduce_chance && age > 5000) {
                const int ox[] = { 0,  1, 1, 1, 0, -1, -1, -1};
                const int oy[] = {-1, -1, 0, 1, 1,  1,  0, -1};
                int available_cells[8] = {0};
                int available_cells_count = 0;
                Cell *candidate_cell = NULL;
                for (int i = 0; i < 8; i++) {
                    int nx = x + ox[i];
                    int ny = y + oy[i];

                    if (nx < 0 || nx > w - 1 || ny < 0 || ny > h - 1)
                        continue;

                    Cell *selected_cell = &idx(p->cells, w, nx, ny);
                    if (!selected_cell->active) {
                        available_cells[available_cells_count++] = i;
                        continue;
                    }

                    if (selected_cell->is_food)
                        continue;

                    // libido?
                    if (!(selected_cell->energy >= selected_cell->reproduce_cost &&
                        cell->energy >= cell->reproduce_cost))
                        continue;

                    candidate_cell = selected_cell;
                }

                // can we have sex?
                if (available_cells_count > 0 && candidate_cell != NULL && 
                    SDL_GetTicks() - cell->last_reproduced >= 500 && 
                    SDL_GetTicks() - candidate_cell->last_reproduced >= 500
                ) {
                    int slot = available_cells[SDL_rand(available_cells_count)];
                    Cell *dest = &idx(p->cells, w, x + ox[slot], y + oy[slot]);

                    mix_genes(cell, candidate_cell, dest);

                    cell->energy = SUB_SAT(cell->energy, cell->reproduce_cost);
                    candidate_cell->energy = SUB_SAT(candidate_cell->energy, candidate_cell->reproduce_cost);
                    cell->last_reproduced = SDL_GetTicks();
                    candidate_cell->last_reproduced = SDL_GetTicks();
                }
            }
            
            // handle eating food
            if (SDL_randf() < EAT_CHANCE) {
                const int ox[] = { 0,  1, 1, 1, 0, -1, -1, -1};
                const int oy[] = {-1, -1, 0, 1, 1,  1,  0, -1};

                for (int i = 0; i < 8; i++) {
                    int nx = x + ox[i];
                    int ny = y + oy[i];

                    if (nx < 0 || nx > w - 1 || ny < 0 || ny > h - 1)
                        continue;
                
                    Cell *selected_cell = &idx(p->cells, w, nx, ny);
                    
                    if (!selected_cell->is_food)
                        continue;

                    cell->energy += FOOD_ENERY_AMOUNT;
                    cell_die(selected_cell);

                    spawn_food(p);
                }
            }

            float fx = 0.0f, fy = 0.0f;

            // move around
            if (SDL_randf() < cell->activity) {
                fx += SDL_randf() * 2.0f - 1.0f;
                fy += SDL_randf() * 2.0f - 1.0f;
            }

            cell->fx = SDL_clamp(fx, -1.0f, 1.0f);
            cell->fy = SDL_clamp(fy, -1.0f, 1.0f);

            int step_x = 0;
            int step_y = 0;

            if (SDL_randf() < SDL_fabs(cell->fx)) {
                step_x = (cell->fx > 0.0f) ? 1 : -1; 
            }
            if (SDL_randf() < SDL_fabs(cell->fy)) {
                step_y = (cell->fy > 0.0f) ? 1 : -1; 
            }

            if (step_x == 0 && step_y == 0)
                continue;

            int nx = SDL_clamp(x + step_x, 0, w - 1);
            int ny = SDL_clamp(y + step_y, 0, h - 1);

            Cell *dest = &idx(p->cells, w, nx, ny);
            if (!dest->active) {
                cell->energy = SUB_SAT(cell->energy, cell->move_cost);
                if (cell->energy > 0)
                    *dest = *cell;
                else
                    printf("no energy\n");
                cell_die(cell);
            }
        }
    }

}

static void render(SimulationState *sim)
{
    PrimordialSoupSim *p = (PrimordialSoupSim *) sim;

    uint32_t w = p->base.grid_w;
    uint32_t h = p->base.grid_h;

    for (int i = 0; i < h * w; i++) {
        p->base.pixels[i] = rgb(212, 212, 212);
    }

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            Cell *cell = &idx(p->cells, w, x, y);
            uint32_t color = 0xFF;

            if (!cell->active)
                continue;

            if (cell->is_food) {
                color = rgb(113, 126, 0);
            } else {

            }

            idx(p->base.pixels, w, x, y) = color;
        }
    }
}

static void destroy(SimulationState *sim)
{
    PrimordialSoupSim *p = (PrimordialSoupSim *) sim;
    free(p->cells);
    free(p->base.pixels);
    free(p);
}

const SimDef PRIMORDIAL_SOUP_SIM = {
    .name    = "primordial",
    .create  = create,
    .update  = update,
    .render  = render,
    .destroy = destroy,
};
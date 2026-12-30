#include "sim.h"

#include <SDL3/SDL.h>

#include <stdio.h>

typedef enum uint8_t {
    DIR_TOP = 1,
    DIR_BOTTOM = 1 << 1,
    DIR_LEFT = 1 << 2,
    DIR_RIGHT = 1 << 3,
    DIR_TOP_RIGHT = 1 << 4,
    DIR_BOTTOM_RIGHT = 1 << 5,
    DIR_BOTTOM_LEFT = 1 << 6,
    DIR_TOP_LEFT = 1 << 7,
} Direction;

typedef struct {
    int8_t dx,dy;
} RelDir;

typedef struct {
    bool active;
    float fx, fy;
    Direction bias_dir;
    float bias_strength;
    uint8_t mag_dirs; // bitfield
    float mag_strength;
    float entropy;
} Cell;

typedef struct {
    SimulationState base;
    Cell *cells;
    unsigned int view_radius;
    uint64_t tick;
} MagnetWorldSim;

void print_byte_bits(uint8_t byte) {
    for (int i = 7; i >= 0; i--) {
        putchar((byte & (1u << i)) ? '1' : '0');
    }
}

static RelDir dir_to_reldir(Direction dir) 
{
    switch (dir) {
        case DIR_TOP:          return (RelDir){ .dx =  0, .dy = -1 };
        case DIR_BOTTOM:       return (RelDir){ .dx =  0, .dy =  1 };
        case DIR_LEFT:         return (RelDir){ .dx = -1, .dy =  0 };
        case DIR_RIGHT:        return (RelDir){ .dx =  1, .dy =  0 };
        case DIR_TOP_RIGHT:    return (RelDir){ .dx =  1, .dy = -1 };
        case DIR_BOTTOM_RIGHT: return (RelDir){ .dx =  1, .dy =  1 };
        case DIR_BOTTOM_LEFT:  return (RelDir){ .dx = -1, .dy =  1 };
        case DIR_TOP_LEFT:     return (RelDir){ .dx = -1, .dy = -1 };
        default:               return (RelDir){ .dx =  0, .dy =  0 };
    }
}

static uint8_t generate_weighted_byte(const int weights[6]) 
{
    const int total_weight = 100;

    int roll = SDL_rand(total_weight);
    int k = 1;
    int cumulative = 0;

    for (int i = 0; i < 6; i++) {
        cumulative += weights[i];
        if (roll < cumulative) {
            k = i + 1;
            break;
        }
    }

    uint8_t bit_indices[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
    uint8_t result = 0;

    for (int i = 0; i < k; i++) {
        int j = i + SDL_rand(8 - i);

        uint8_t temp = bit_indices[i];
        bit_indices[i] = bit_indices[j];
        bit_indices[j] = temp;

        result |= (uint8_t) (1u << bit_indices[i]);
    }

    return result;
}

static SimulationState *create(uint32_t w, uint32_t h)
{
    MagnetWorldSim *m = calloc(1, sizeof(*m));
    m->base.grid_w = w;
    m->base.grid_h = h;
    m->base.tick_interval_ms = 100;
    m->base.pixels = calloc(w * h, sizeof(uint32_t));
    m->cells = calloc(w * h, sizeof(Cell));
    m->view_radius = 1;

    Cell *cells = m->cells;
    
                // Cell *cell = &idx(cells, 2, 5);
                // cell->active = true;
                // cell->bias_dir = generate_weighted_byte((int[6]) {100});
                // // cell->bias_strength = SDL_randf() * 0.05f;
                // cell->entropy = SDL_randf() * 0.1f;
                // cell->fx = 0.0f;
                // cell->fy = 0.0f;

                //     cell->mag_dirs = DIR_BOTTOM_LEFT;
                //     cell->mag_strength = 0.7f + SDL_randf() * 0.25f;

                //     Cell *cell2 = &idx(cells, 7, 5);
                // cell2->active = true;
                // cell2->bias_dir = generate_weighted_byte((int[6]) {100});
                // // cell->bias_strength = SDL_randf() * 0.05f;
                // cell2->entropy = SDL_randf() * 0.1f;
                // cell2->fx = 0.0f;
                // cell2->fy = 0.0f;

                //     cell2->mag_dirs = DIR_BOTTOM_RIGHT;
                //     cell2->mag_strength = 0.7f + SDL_randf() * 0.25f;

    // for (int y = GRID_H / 3; y < (GRID_H / 3) * 2; y++) {
    //     for (int x = GRID_W / 3; x < (GRID_W / 3) * 2; x++) {
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (SDL_randf() < 0.1) {
                Cell *cell = &idx(cells, w, x, y);
                cell->active = true;
                cell->bias_dir = generate_weighted_byte((int[6]) {100});
                // cell->bias_strength = SDL_randf() * 0.05f;
                cell->entropy = SDL_randf() * 0.3f;
                cell->fx = 0.0f;
                cell->fy = 0.0f;

                // Assign magnetic cells
                if (SDL_randf() < 0.5) {
                    // cell->mag_dirs = generate_weighted_byte((int[]) {10, 25, 30, 20, 10, 5});
                    cell->mag_dirs = generate_weighted_byte((int[6]) {0,0,0,100});
                    // print_byte_bits(cell->mag_dirs);
                    // printf("\n");
                    cell->mag_strength = 0.7f + SDL_randf() * 0.25f;
                }
            }
        }
    }

    return (SimulationState *) m;
}

static void update(SimulationState *sim, uint64_t tick)
{
    (void) tick;

    MagnetWorldSim *m = (MagnetWorldSim *) sim;
    uint32_t grid_w = m->base.grid_w;
    uint32_t grid_h = m->base.grid_h;
    unsigned int view_radius = m->view_radius;

    for (int y = 0; y < grid_h; y++) {
        for (int x = 0; x < grid_w; x++) {
            Cell *cell = &idx(m->cells, grid_w, x, y);
            
            if (!cell->active)
                continue;

            float fx = 0.0f, fy = 0.0f;
            
            if (cell->mag_strength > 0.0f) {

                for (int oy = -view_radius; oy <= view_radius; oy++) {
                    for (int ox = -view_radius; ox <= view_radius; ox++) {
                        if (ox == 0 && oy == 0)
                            continue;

                        int nx = x + ox;
                        int ny = y + oy;
                        if (nx < 0 || nx >= grid_w || ny < 0 || ny >= grid_h)
                            continue;

                        if (!idx(m->cells, grid_w, nx, ny).active)
                            continue;

                        for (int i = 0; i < 8; i++) {
                            Direction dir = (cell->mag_dirs & (1u << i));
                            bool is_attract = dir != 0;
                            float attract_factor = is_attract ? 1 : 1;
                            RelDir md = dir_to_reldir(1u << i);

                            int dot = ox * md.dx + oy * md.dy;
                            if (dot <= 0)
                                continue;
    
                            float dist_sq = (float)(ox * ox + oy * oy);
                            float dist = SDL_sqrtf(dist_sq);
    
                            float alignment = (float) dot / dist;
                            float pull = attract_factor * (cell->mag_strength * alignment) / dist_sq;
    
                            fx += (ox / dist) * pull;
                            fy += (oy / dist) * pull;
                        }
                    }
                }
            }

            // Compute latent bias
            RelDir bias_vec = dir_to_reldir(cell->bias_dir);
            fx += bias_vec.dx * cell->bias_strength;
            fy += bias_vec.dy * cell->bias_strength;

            // Handle entropy (randomized movement)
            if (SDL_randf() < cell->entropy) {
                fx += SDL_randf() * 2.0f - 1.0f;
                fy += SDL_randf() * 2.0f - 1.0f;
            }

            cell->fx = SDL_clamp(fx, -1.0f, 1.0f);
            cell->fy = SDL_clamp(fy, -1.0f, 1.0f);
            
            // Handle edge bouncing
            if (x == 0)
                cell->fx = 1.0f;
            else if (x == grid_w - 1)
                cell->fx = -1.0f;
            else if (y == 0)
                cell->fy = 1.0f;
            else if (y == grid_h - 1)
                cell->fy = -1.0f;

            printf("x:%f y:%f\n", cell->fx, cell->fy);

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

            int nx = SDL_clamp(x + step_x, 0, grid_w - 1);
            int ny = SDL_clamp(y + step_y, 0, grid_h - 1);

            Cell *dest = &idx(m->cells, grid_w, nx, ny);
            if (!dest->active) {
                *dest = *cell;
                *cell = (Cell) {0};
            }
        }
    }
}

static void render(SimulationState *sim) 
{
    MagnetWorldSim *m = (MagnetWorldSim *) sim;
    uint32_t grid_w = m->base.grid_w;
    uint32_t grid_h = m->base.grid_h;

    for (int i = 0; i < grid_h * grid_w; i++) {
        m->base.pixels[i] = rgb(212, 212, 212);
    }

    for (int y = 0; y < grid_h; y++) {
        for (int x = 0; x < grid_w; x++) {
            Cell *cell = &idx(m->cells, grid_w, x, y);

            if (!cell->active)
                continue;

            // color cells based on force
            float force = SDL_clamp( 
                SDL_sqrt((cell->fx * cell->fx) + (cell->fy * cell->fy)),
                0.0f, 
                1.0f
            );
            // float force = cell->mag_strength;
            idx(m->base.pixels, grid_w, x, y) = rgb((uint8_t)(force * 255.0f), 0, (uint8_t)(1.0f - force * 255.0f));
        }
    }
}

static void destroy(SimulationState *sim)
{
    MagnetWorldSim *m = (MagnetWorldSim *)sim;
    free(m->cells);
    free(m->base.pixels);
    free(m);
}

const SimDef MAGNET_WORLD_SIM = {
    .name    = "magnet",
    .create  = create,
    .update  = update,
    .render  = render,
    .destroy = destroy,
};
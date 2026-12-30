#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>

#include "sim.h"

extern const SimDef MAGNET_WORLD_SIM;
extern const SimDef PRIMORDIAL_SOUP_SIM;

static const SimDef *const SIM_REGISTRY[] = {
    &MAGNET_WORLD_SIM,
    &PRIMORDIAL_SOUP_SIM,
};
static const size_t SIM_COUNT = sizeof(SIM_REGISTRY) / sizeof(SIM_REGISTRY[0]);

static const SimDef *find_sim(const char *name)
{
    for (size_t i = 0; i < SIM_COUNT; i++) {
        if (strcmp(SIM_REGISTRY[i]->name, name) == 0) {
            return SIM_REGISTRY[i];
        }
    }
    return NULL;
}

int main(int argc, char* argv[])
{
    const SimDef *def = find_sim("primordial");
    // const SimDef *def = find_sim("magnet");

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_srand(0);

    SimulationState *sim = def->create(50, 50);

    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    if (!SDL_CreateWindowAndRenderer("Untitled Automata Sim", 800, 800, 0, &window, &renderer)) {
        fprintf(stderr, "SDL_CreateWindowAndRenderer failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_SetRenderDrawColor(renderer, 0, 120, 255, 255);
    SDL_SetRenderVSync(renderer, 1);

    SDL_Texture *texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_RGBA8888,
        SDL_TEXTUREACCESS_STREAMING,
        sim->grid_w,
        sim->grid_h
    );
    if (!texture) {
        fprintf(stderr, "SDL_CreateTexture failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);

    def->render(sim);
    SDL_UpdateTexture(texture, NULL, sim->pixels, (int)(sim->grid_w * sizeof(uint32_t)));

    uint64_t last_time = SDL_GetTicks();
    uint64_t accumulator = 0;
    bool running = true;
    SDL_Event event;

    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
            }
        }

        uint64_t now = SDL_GetTicks();
        uint64_t dt = now - last_time;
        last_time = now;

        if (dt > 250) {
            dt = 250;
        }
        accumulator += dt;

        bool stepped = false;
        while (accumulator >= sim->tick_interval_ms) {
            sim->curr_tick = now;
            def->update(sim, now);
            accumulator -= sim->tick_interval_ms;
            stepped = true;
        }

        if (stepped) {
            def->render(sim);
            SDL_UpdateTexture(texture, NULL, sim->pixels, sim->grid_w * sizeof(uint32_t));
        }

        // TODO: Use locks probably
        SDL_RenderClear(renderer);

        SDL_RenderTexture(renderer, texture, NULL, NULL);
        SDL_RenderPresent(renderer);
    }

    def->destroy(sim);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
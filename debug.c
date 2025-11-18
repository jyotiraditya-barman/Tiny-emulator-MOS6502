#include <SDL2/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <time.h>

void applyCRT(SDL_Renderer *renderer, int width, int height, float time)
{
    // 1️⃣ Apply scanlines
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 40);
    for (int y = 0; y < height; y += 2)
        SDL_RenderDrawLine(renderer, 0, y, width, y);

    // 2️⃣ Apply vignette (dark corners)
    for (int y = 0; y < height; y += 4)
    {
        for (int x = 0; x < width; x += 4)
        {
            float dx = (x - width / 2.0f) / (width / 2.0f);
            float dy = (y - height / 2.0f) / (height / 2.0f);
            float dist = sqrtf(dx * dx + dy * dy);
            int alpha = (int)(dist * 180);
            if (alpha > 80) alpha = 80;
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, alpha);
            SDL_RenderDrawPoint(renderer, x, y);
        }
    }

    // 3️⃣ Apply flicker (small random brightness change)
    if (rand() % 20 == 0)
    {
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 10);
        SDL_RenderFillRect(renderer, NULL);
    }
}
void main(){
float t = SDL_GetTicks() / 1000.0f;
applyCRT(renderer, SCREEN_WIDTH, SCREEN_HEIGHT, t);
SDL_RenderPresent(renderer);
}
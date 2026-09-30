#include "visualization.h"

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

enum { VIEW_WIDTH = 1000, VIEW_HEIGHT = 720, CATALOGUE_ROWS = 8,
       CATALOGUE_X = 680, CATALOGUE_Y = 140, CATALOGUE_WIDTH = 300,
       CATALOGUE_ROW_HEIGHT = 70, BOARD_X = 20, BOARD_Y = 116 };

typedef struct {
  char board[SIZE][SIZE];
  int area;
  int footprint[2];
} snapshot_t;

typedef struct {
  SDL_Mutex *mutex;
  snapshot_t latest;
  bool done;
  double elapsed;
  double (*solve)(void *);
  void *context;
} visualization_t;

/* Set before starting the worker, cleared only after joining it. OpenMP
   descendants finish inside the callback. No writes occur during publication. */
static visualization_t *active;

void visualization_publish(const char board[SIZE][SIZE], int area,
                           const int footprint[2]) {
  if (!active) {
    return;
  }
  SDL_LockMutex(active->mutex);
  memcpy(active->latest.board, board, sizeof(active->latest.board));
  active->latest.area = area;
  memcpy(active->latest.footprint, footprint, sizeof(active->latest.footprint));
  SDL_UnlockMutex(active->mutex);
}

static int SDLCALL solver_worker(void *data) {
  visualization_t *view = data;
  double elapsed = view->solve(view->context);
  SDL_LockMutex(view->mutex);
  view->elapsed = elapsed;
  view->done = true;
  SDL_UnlockMutex(view->mutex);
  return 0;
}

static void cell_color(SDL_Renderer *renderer, unsigned int id) {
  SDL_SetRenderDrawColor(renderer, 70 + (id * 97) % 160,
                         70 + (id * 57) % 160, 70 + (id * 137) % 160, 255);
}

static void label(SDL_Renderer *renderer, float x, float y, const char *text) {
  SDL_SetRenderDrawColor(renderer, 235, 239, 245, 255);
  SDL_RenderDebugText(renderer, x, y, text);
}

static bool draw(SDL_Renderer *renderer, const snapshot_t *snapshot,
                 const cell_t *cells, int n, int scroll, bool started,
                 bool completed, const char *method, double elapsed,
                 const int *shapes) {
  char text[128];
  SDL_SetRenderDrawColor(renderer, 22, 26, 34, 255);
  SDL_RenderClear(renderer);
  snprintf(text, sizeof(text), "Floorplan | %s | Space / Enter: start | Escape / close: exit", method);
  label(renderer, 20, 20, text);
  label(renderer, 20, 40, "Catalogue: wheel / arrows / Page Up / Down: scroll | Click cell: next shape");
  if (started) {
    SDL_FRect status = {16, 58, VIEW_WIDTH - 32, 20};
    if (completed) {
      SDL_SetRenderDrawColor(renderer, 25, 115, 55, 255);
    } else {
      SDL_SetRenderDrawColor(renderer, 170, 35, 40, 255);
    }
    SDL_RenderFillRect(renderer, &status);
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    if (completed) {
      snprintf(text, sizeof(text), "Complete (%g s) - close the window to return to terminal results", elapsed);
    } else {
      snprintf(text, sizeof(text), "Solving - closing the window lets computation finish");
    }
    SDL_RenderDebugText(renderer, 20, 64, text);
  } else {
    label(renderer, 20, 64, "Ready - inspect cells, then press Space or Enter");
  }
  if (snapshot->area) {
    snprintf(text, sizeof(text), "Best area: %d   Footprint: %d x %d",
             snapshot->area, snapshot->footprint[0], snapshot->footprint[1]);
  } else {
    snprintf(text, sizeof(text), "Board: %d x %d   No complete placement yet", SIZE, SIZE);
  }
  label(renderer, BOARD_X, 90, text);

  const float step = 576.0f / SIZE;
  for (int row = 0; row < SIZE; row++) {
    for (int col = 0; col < SIZE; col++) {
      unsigned char id = (unsigned char)snapshot->board[row][col];
      if (id) {
        cell_color(renderer, id);
      } else {
        SDL_SetRenderDrawColor(renderer, completed ? 58 : 39,
                               completed ? 65 : 45, completed ? 78 : 56, 255);
      }
      SDL_FRect square = {BOARD_X + col * step, BOARD_Y + row * step,
                          step - 1, step - 1};
      SDL_RenderFillRect(renderer, &square);
    }
  }

  if (n > 0) {
    snprintf(text, sizeof(text), "Cells %c-%c (%d total)", 'A' + scroll,
             'A' + min(scroll + CATALOGUE_ROWS, n) - 1, n);
  } else {
    snprintf(text, sizeof(text), "No cells");
  }
  label(renderer, CATALOGUE_X, 90, text);
  label(renderer, CATALOGUE_X, 116, "Click a cell to cycle its shapes");
  for (int index = 0; index < CATALOGUE_ROWS && scroll + index < n; index++) {
    int id = scroll + index + 1;
    float y = CATALOGUE_Y + index * CATALOGUE_ROW_HEIGHT;
    snprintf(text, sizeof(text), "Cell %c | shapes: %d", 'A' + id - 1, cells[id].n);
    label(renderer, CATALOGUE_X, y, text);
    if (cells[id].n > 0) {
      int shape = shapes[id];
      int rows = cells[id].alt[shape][0], cols = cells[id].alt[shape][1];
      if (rows > 0 && cols > 0) {
        float scale = min(100.0f / cols, 40.0f / rows);
        SDL_FRect preview = {CATALOGUE_X, y + 16, cols * scale, rows * scale};
        cell_color(renderer, (unsigned char)id);
        SDL_RenderFillRect(renderer, &preview);
      }
      snprintf(text, sizeof(text), "%d/%d: %d x %d", shape + 1, cells[id].n, rows, cols);
      label(renderer, CATALOGUE_X + 112, y + 30, text);
    }
  }
  return SDL_RenderPresent(renderer);
}

int visualization_run(const cell_t *cells, int n, const char *method,
                      double (*solve)(void *), void *context) {
  visualization_t view = {0};
  SDL_Window *window = NULL;
  SDL_Renderer *renderer = NULL;
  SDL_Thread *worker = NULL;
  int result = 1, scroll = 0;
  bool started = false, closing = false, final_drawn = false;
  snapshot_t snapshot = {0};
  int *shapes = NULL;
  view.solve = solve;
  view.context = context;

  SDL_SetMainReady();
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    goto error;
  }
  if (!SDL_CreateWindowAndRenderer("Floorplan", VIEW_WIDTH, VIEW_HEIGHT,
                                   SDL_WINDOW_RESIZABLE, &window, &renderer)) {
    goto error;
  }
  if (!SDL_SetRenderLogicalPresentation(renderer, VIEW_WIDTH, VIEW_HEIGHT,
                                        SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
    goto error;
  }
  view.mutex = SDL_CreateMutex();
  if (!view.mutex) {
    goto error;
  }
  shapes = SDL_calloc((size_t)n + 1, sizeof(*shapes));
  if (!shapes) {
    SDL_OutOfMemory();
    goto error;
  }
  if (!draw(renderer, &snapshot, cells, n, scroll, false, false, method, 0, shapes)) {
    goto error;
  }
  Uint64 next_frame = SDL_GetTicks() + 34;
  while (!closing) {
    SDL_Event event;
    /* Wait briefly between event batches, even when there are no improvements. */
    if (SDL_WaitEventTimeout(&event, 8)) {
      do {
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
          closing = true;
        } else if (event.type == SDL_EVENT_KEY_DOWN) {
          SDL_Keycode key = event.key.key;
          if (key == SDLK_ESCAPE) {
            closing = true;
          } else if (!closing && !started &&
                     (key == SDLK_SPACE || key == SDLK_RETURN || key == SDLK_KP_ENTER)) {
            active = &view;
            worker = SDL_CreateThread(solver_worker, "floorplan-solver", &view);
            if (!worker) {
              goto error;
            }
            started = true;
          } else if (key == SDLK_DOWN) {
            scroll++;
          } else if (key == SDLK_UP) {
            scroll--;
          } else if (key == SDLK_PAGEDOWN) {
            scroll += CATALOGUE_ROWS;
          } else if (key == SDLK_PAGEUP) {
            scroll -= CATALOGUE_ROWS;
          }
        } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                   event.button.button == SDL_BUTTON_LEFT) {
          if (!SDL_ConvertEventToRenderCoordinates(renderer, &event)) {
            goto error;
          }
          float x = event.button.x, y = event.button.y;
          if (x >= CATALOGUE_X && x < CATALOGUE_X + CATALOGUE_WIDTH &&
              y >= CATALOGUE_Y &&
              y < CATALOGUE_Y + CATALOGUE_ROWS * CATALOGUE_ROW_HEIGHT) {
            int id = scroll + (int)((y - CATALOGUE_Y) / CATALOGUE_ROW_HEIGHT) + 1;
            if (id <= n && cells[id].n > 0) {
              shapes[id] = (shapes[id] + 1) % cells[id].n;
            }
          }
        } else if (event.type == SDL_EVENT_MOUSE_WHEEL) {
          float delta = event.wheel.y;
          if (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
            delta = -delta;
          }
          scroll += delta > 0 ? -1 : delta < 0 ? 1 : 0;
        }
        scroll = max(0, min(scroll, max(0, n - CATALOGUE_ROWS)));
      } while (SDL_PollEvent(&event));
    }
    if (!closing && SDL_GetTicks() >= next_frame) {
      bool done;
      double elapsed;
      SDL_LockMutex(view.mutex);
      snapshot = view.latest;
      done = view.done;
      elapsed = view.elapsed;
      SDL_UnlockMutex(view.mutex);
      /* Present the final snapshot once before showing completion. */
      if (!draw(renderer, &snapshot, cells, n, scroll, started, final_drawn,
                method, elapsed, shapes)) {
        goto error;
      }
      final_drawn = done;
      next_frame = SDL_GetTicks() + 34;
    }
  }
  result = 0;
  goto cleanup;

error:
  fprintf(stderr, "Error: visualization failed: %s\n", SDL_GetError());
cleanup:
  /* Hide immediately on close, but keep mailbox/context alive until all work ends. */
  if (window) {
    SDL_HideWindow(window);
  }
  if (worker) {
    SDL_WaitThread(worker, NULL);
  }
  active = NULL;
  SDL_free(shapes);
  SDL_DestroyMutex(view.mutex);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
  if (result == 0 && !started) {
    solve(context);
  }
  return result;
}

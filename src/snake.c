#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdlib.h>

#define WIDTH 900
#define HEIGHT 600
#define CELL_SIZE 15

#define ROWS (HEIGHT / CELL_SIZE)
#define COLUMNS (WIDTH / CELL_SIZE)

#define FRAME_DELAY_MS 16
#define TICK_MS 150

typedef struct {
  int x;
  int y;
} Cell;

typedef enum { DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT } Direction;

typedef struct SnakeNode {
  Cell cell;
  struct SnakeNode* next;
} SnakeNode;

typedef struct GameState {
  SnakeNode* body;
  Direction dir;
  Direction pending;
  bool has_pending;
  bool game_over;
  Uint64 last_tick;
  int grow_pending;  // Segments still owed; consumed one per successful move.
  Cell food;
  bool has_food;  // False when the grid is full or before first spawn.
} GameState;

static bool is_opposite(Direction a, Direction b) {
  switch (a) {
    case DIR_UP:
      return b == DIR_DOWN;
    case DIR_DOWN:
      return b == DIR_UP;
    case DIR_LEFT:
      return b == DIR_RIGHT;
    case DIR_RIGHT:
      return b == DIR_LEFT;
  }
  return false;
}

static bool push_front(GameState* s, Cell c) {
  SnakeNode* node = malloc(sizeof(*node));
  if (node == NULL) return false;
  node->cell = c;
  node->next = s->body;
  s->body = node;
  return true;
}

static void pop_tail(SnakeNode* head) {
  SnakeNode* prev = head;
  while (prev->next->next != NULL) {
    prev = prev->next;
  }
  free(prev->next);
  prev->next = NULL;
}

// Number of segment currently in the chain. Pure query, no mutation.
static int snake_length(const GameState* s) {
  int count = 0;
  for (const SnakeNode* n = s->body; n != NULL; n = n->next) {
    count++;
  }
  return count;
}

static bool spawn_food(GameState* s) {
  // 1. Mark for chain.
  // 2. Counting free cell.
  // 3. if none -> retrun false.
  // 4. Using k = SDL_rand(free), walk grid to the k-th free cell.
  // 5. s->food = that cells, s->has_food = true, return true.
}

static bool handle_events(GameState* s) {
  SDL_Event event;
  bool quit = false;

  while (SDL_PollEvent(&event)) {
    if (event.type == SDL_EVENT_QUIT) {
      quit = true;
    } else if (event.type == SDL_EVENT_KEY_DOWN) {
      if (event.key.key == SDLK_ESCAPE) {
        quit = true;
      } else if (!s->game_over) {
        // Record intent only; the tick applies it.
        switch (event.key.key) {
          case SDLK_RIGHT:
          case SDLK_D:
            s->pending = DIR_RIGHT;
            s->has_pending = true;
            break;
          case SDLK_LEFT:
          case SDLK_A:
            s->pending = DIR_LEFT;
            s->has_pending = true;
            break;
          case SDLK_UP:
          case SDLK_W:
            s->pending = DIR_UP;
            s->has_pending = true;
            break;
          case SDLK_DOWN:
          case SDLK_S:
            s->pending = DIR_DOWN;
            s->has_pending = true;
            break;
          case SDLK_SPACE:
            s->grow_pending++;
            break;
        }
      }
    }
  }
  return quit;
}

// Would moving the head to target hit a segment that survives this tick?
// The current tail is exempt unless the snake grows.
static bool hits_body(const GameState* s, Cell target, bool will_grow) {
  for (const SnakeNode* n = s->body; n != NULL; n = n->next) {
    if (n->cell.x == target.x && n->cell.y == target.y) {
      if (n->next == NULL && !will_grow) {
        // Tail vacates this cell, keep checking the rest.
        continue;
      }
      return true;
    }
  }
  // No surviving segment occupies target.
  return false;
}

static void update_game(GameState* s) {
  Uint64 now = SDL_GetTicks();
  if (!s->game_over && now - s->last_tick >= TICK_MS) {
    s->last_tick += TICK_MS;

    if (s->has_pending) {
      if (!is_opposite(s->dir, s->pending)) {
        s->dir = s->pending;
      }
      s->has_pending = false;
    }

    int nx = s->body->cell.x;
    int ny = s->body->cell.y;

    // Advance the head by one cell in the current s->dir
    switch (s->dir) {
      case DIR_RIGHT:
        nx += 1;
        break;
      case DIR_LEFT:
        nx -= 1;
        break;
      case DIR_UP:
        ny -= 1;
        break;
      case DIR_DOWN:
        ny += 1;
        break;
    }

    bool will_grow = (s->grow_pending > 0 && snake_length(s) < ROWS * COLUMNS);

    // Validate: static predicate (walls), the dynamic predicate (body).
    if (nx < 0 || nx >= COLUMNS || ny < 0 || ny >= ROWS) {
      s->game_over = true;
    } else if (hits_body(s, (Cell){nx, ny}, will_grow)) {
      s->game_over = true;
    } else {
      Cell next_cell = {nx, ny};
      if (!push_front(s, next_cell)) {
        SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Failed to allocate new head!\n");
        s->game_over = true;
      } else {
        // Grow by keeping the tail; otherwise slide the chain.
        if (will_grow) {
          s->grow_pending--;
        } else {
          pop_tail(s->body);
        }
      }
    }
  }
}

static void render_game(SDL_Renderer* r, const GameState* s) {
  // Set color background (Example dark blue / RGB 30, 30, 50)
  SDL_SetRenderDrawColor(r, 30, 30, 50, 255);

  SDL_RenderClear(r);

  SDL_SetRenderDrawColor(r, 0, 255, 0, 255);
  for (const SnakeNode* n = s->body; n != NULL; n = n->next) {
    SDL_FRect rect;
    rect.w = CELL_SIZE;
    rect.h = CELL_SIZE;
    rect.x = n->cell.x * CELL_SIZE;
    rect.y = n->cell.y * CELL_SIZE;

    SDL_RenderFillRect(r, &rect);
  }

  // Present the backbuffer to the screen
  SDL_RenderPresent(r);
}

static void free_body(SnakeNode* n) {
  while (n != NULL) {
    SnakeNode* next = n->next;  // Save before free
    free(n);
    n = next;
  }
}

int main(void) {
  int exit_code = 1;

  SDL_Window* window = NULL;
  SDL_Renderer* renderer = NULL;
  bool done = false;
  GameState state = {
      .body = NULL,
      .dir = DIR_RIGHT,
      .pending = DIR_RIGHT,
      .has_pending = false,
      .game_over = false,
      .grow_pending = 0,
  };

  if (!SDL_Init(SDL_INIT_VIDEO)) {
    SDL_LogError(SDL_LOG_CATEGORY_ERROR, "System failed to initialize: %s\n",
                 SDL_GetError());
    goto cleanup;
  }

  window = SDL_CreateWindow("Snake", WIDTH, HEIGHT, 0);

  if (window == NULL) {
    SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Could not create window: %s\n",
                 SDL_GetError());
    goto cleanup;
  }

  // Best-effort centering; some window managers ignore this
  SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);

  SDL_RaiseWindow(window);

  renderer = SDL_CreateRenderer(window, NULL);

  // Renderer creation failed; cleanup handles all acquired resources.
  if (renderer == NULL) {
    SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Could not create renderer: %s\n",
                 SDL_GetError());
    goto cleanup;
  }

  state.last_tick = SDL_GetTicks();

  // TEMPORARY test data
  // Heap allocation to linked list snake body
  if (!push_front(&state, (Cell){COLUMNS / 2 - 2, ROWS / 2}) ||
      !push_front(&state, (Cell){COLUMNS / 2 - 1, ROWS / 2}) ||
      !push_front(&state, (Cell){COLUMNS / 2, ROWS / 2})) {
    SDL_LogError(SDL_LOG_CATEGORY_ERROR, "Failed to allocate snake head!\n");
    goto cleanup;
  }

  // Game loop: input -> update -> render
  while (!done) {
    if (handle_events(&state)) done = true;
    update_game(&state);

    render_game(renderer, &state);

    SDL_Delay(FRAME_DELAY_MS);
  }
  exit_code = 0;

// Single exit path: release in reverse order of acquisition.
cleanup:
  free_body(state.body);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return exit_code;
}

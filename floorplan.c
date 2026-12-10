/* Original code from the Application Kernel Matrix by Cray */

#include "floorplan.h"
#include "visualization.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <omp.h>

int min_area;
char best_board[SIZE][SIZE];
int min_footprint[2];
static int benchmark = 0;

void usage(const char *program) {
  fprintf(stderr,
          "Usage: %s -i FILE [-m NAME] [-g]\n"
          "Usage: %s -i FILE [-m NAME] [-g | -b]\n"
          "  -i FILE  Input file\n"
          "  -m NAME  Implementation (default: sequential)\n"
          "           sequential, parallel\n"
          "  -g       Open visualization (requires FLOORPLAN_GRAPHICS=ON)\n"
          "  -b       Benchmark: CSV only, no visualization; mutually exclusive with -g\n"
          "           threads,input,cells,minimal area,result check,implementation,time (seconds)\n"
          "  -h       Show help\n",
          program);
}

void free_cells(cell_t *cells, const int n) {
  if (!cells) {
    return;
  }
  for (int i = 0; i < n + 1; i++) {
    if (cells[i].alt) {
      for (int j = 0; j < cells[i].n; j++) {
        if (cells[i].alt[j]) {
          free(cells[i].alt[j]);
        }
      }
      free(cells[i].alt);
    }
  }
  free(cells);
}

/* compute all possible locations for nw corner for cell */
int starts(const int id, const int shape, int corners[SIZE][2],
           const cell_t *cells) {
  int i, n, top, bot, lhs, rhs;

  /* size of cell */
  const int rows = cells[id].alt[shape][0];
  const int cols = cells[id].alt[shape][1];

  /* the cells to the left and above */
  const int left = cells[id].left;
  const int above = cells[id].above;

  /* if there is a vertical and horizontal dependence */
  if (left >= 0 && above >= 0) {
    top = cells[above].bot + 1;
    lhs = cells[left].rhs + 1;
    bot = top + rows;
    rhs = lhs + cols;

    /* if footprint of cell touches the cells to the left and above */
    if (top <= cells[left].bot && bot >= cells[left].top &&
        lhs <= cells[above].rhs && rhs >= cells[above].lhs) {
      n = 1;
      corners[0][0] = top;
      corners[0][1] = lhs;
    } else {
      n = 0;
    }

    /* if there is only a horizontal dependence */
  } else if (left >= 0) {
    /* highest initial row is top of cell to the left - rows */
    top = max(cells[left].top - rows + 1, 0);
    /* lowest initial row is bottom of cell to the left */
    bot = min(cells[left].bot, SIZE);
    n = bot - top + 1;

    for (i = 0; i < n; i++) {
      corners[i][0] = i + top;
      corners[i][1] = cells[left].rhs + 1;
    }

  } else {
    /* leftmost initial col is lhs of cell above - cols */
    lhs = max(cells[above].lhs - cols + 1, 0);
    /* rightmost initial col is rhs of cell above */
    rhs = min(cells[above].rhs, SIZE);
    n = rhs - lhs + 1;

    for (i = 0; i < n; i++) {
      corners[i][0] = cells[above].bot + 1;
      corners[i][1] = i + lhs;
    }
  }

  return n;
}

/* lay the cell down on the board in the rectangular space defined
   by the cells top, bottom, left, and right edges. If the cell can
   not be layed down, return 0; else 1.
*/
int lay_down(const int id, char board[SIZE][SIZE], const cell_t *cells) {
  const int top = cells[id].top;
  const int bot = cells[id].bot;
  const int lhs = cells[id].lhs;
  const int rhs = cells[id].rhs;

  for (int i = top; i <= bot; i++) {
    for (int j = lhs; j <= rhs; j++) {
      if (board[i][j] == 0)
        board[i][j] = (char)id;
      else
        return 0;
    }
  }

  return 1;
}

int read_input(const char *file, int *n, cell_t **cells, int *solution) {
  FILE *input = fopen(file, "r");
  if (!input) {
    perror("open input file");
    return 1;
  }

  if (fscanf(input, "%d", n) == EOF) {
    perror("read `n' from input file");
    return 1;
  }

  *cells = (cell_t *)malloc((*n + 1) * sizeof(cell_t));
  if (!*cells) {
    perror("allocate cells");
    goto _read_input_error;
  }

  (*cells)[0].n = 0;
  (*cells)[0].alt = NULL;
  (*cells)[0].top = 0;
  (*cells)[0].bot = 0;
  (*cells)[0].lhs = -1;
  (*cells)[0].rhs = -1;
  (*cells)[0].left = 0;
  (*cells)[0].above = 0;
  (*cells)[0].next = 0;

  for (int i = 1; i < *n + 1; i++) {
    if (fscanf(input, "%d", &(*cells)[i].n) == EOF) {
      perror("read `i'-th cell (`n') from input file");
      goto _read_input_error;
    }

    (*cells)[i].alt = (int **)malloc((*cells)[i].n * sizeof(int *));
    if (!(*cells)[i].alt) {
      perror("allocate `i'-th cell (`alt')");
      goto _read_input_error;
    }

    for (int j = 0; j < (*cells)[i].n; j++) {
      (*cells)[i].alt[j] = (int *)malloc(2 * sizeof(int));
      if (!(*cells)[i].alt[j]) {
        perror("allocate `i'-th cell (`j'-th `alt')");
        goto _read_input_error;
      }
      if (fscanf(input, "%d", &(*cells)[i].alt[j][0]) == EOF) {
        perror("read `i'-th cell (`j,0'-th `alt') from input file");
        goto _read_input_error;
      }
      if (fscanf(input, "%d", &(*cells)[i].alt[j][1]) == EOF) {
        perror("read `i'-th cell (`j,1'-th `alt') from input file");
        goto _read_input_error;
      }
    }

    if (fscanf(input, "%d", &(*cells)[i].left) == EOF) {
      perror("read `i'-th cell (`left') from input file");
      goto _read_input_error;
    }
    if (fscanf(input, "%d", &(*cells)[i].above) == EOF) {
      perror("read `i'-th cell (`above') from input file");
      goto _read_input_error;
    }
    if (fscanf(input, "%d", &(*cells)[i].next) == EOF) {
      perror("read `i'-th cell (`next') from input file");
      goto _read_input_error;
    }
  }

  if (!feof(input)) {
    if (fscanf(input, "%d", solution) == EOF) {
      perror("read `solution' from input file");
      goto _read_input_error;
    }
  }

  if (fclose(input) != 0) {
    perror("close input file");
    goto _read_input_error;
  }

  return 0;

_read_input_error:
  free_cells(*cells, *n);
  *cells = NULL;
  if (input) {
    if (fclose(input) != 0) {
      perror("close input file");
    }
  }

  return 1;
}

void print_output() {
  for (int i = 0; i < min_footprint[0]; i++) {
    for (int j = 0; j < min_footprint[1]; j++) {
      if (best_board[i][j] == 0) {
        printf(" ");
      } else
        printf("%c", 65 + best_board[i][j] - 1);
    }
    printf("\n");
  }
}

int add_cell_sequential(const int id, const int footprint[2],
                        const char board[SIZE][SIZE], const cell_t *cells,
                        const int n) {
  int nn, area;

  char local_board[SIZE][SIZE];
  int local_footprint[2], local_corners[SIZE][2];

  int nn2 = 0;
  /* for each possible shape */
  for (int i = 0; i < cells[id].n; i++) {
    /* compute all possible locations for the north-west corner */
    nn = starts(id, i, local_corners, cells);
    nn2 += nn;
    /* for all possible locations */
    for (int j = 0; j < nn; j++) {
      cell_t *local_cells = (cell_t *)alloca(sizeof(cell_t) * (n + 1));
      memcpy(local_cells, cells, sizeof(cell_t) * (n + 1));
      /* extent of shape */
      local_cells[id].top = local_corners[j][0];
      local_cells[id].bot = local_cells[id].top + local_cells[id].alt[i][0] - 1;
      local_cells[id].lhs = local_corners[j][1];
      local_cells[id].rhs = local_cells[id].lhs + local_cells[id].alt[i][1] - 1;

      memcpy(local_board, board, sizeof(char) * SIZE * SIZE);

      /* if the cell cannot be placed, prune search */
      if (!lay_down(id, local_board, local_cells)) {
#if VERBOSE > 0
        printf("Chip %d, shape %d does not fit.\n", id, i);
        if (!benchmark) printf("Chip %d, shape %d does not fit.\n", id, i);
#endif
        goto _end;
      }

      /* calculate new footprint of board and area of footprint */
      local_footprint[0] = max(footprint[0], local_cells[id].bot + 1);
      local_footprint[1] = max(footprint[1], local_cells[id].rhs + 1);
      area = local_footprint[0] * local_footprint[1];

      /* if it was the last cell */
      if (local_cells[id].next == 0) {
        /* if area is minimum, update global values */
        if (area < min_area) {
          min_area = area;
          min_footprint[0] = local_footprint[0];
          min_footprint[1] = local_footprint[1];
          memcpy(best_board, local_board, sizeof(char) * SIZE * SIZE);
          visualization_publish(best_board, min_area, min_footprint);
#if VERBOSE > 0
          printf("N %d\n", min_area);
          if (!benchmark) printf("N %d\n", min_area);
#endif
        }

        /* if area is less than best area */
      } else if (area < min_area) {
        nn2 += add_cell_sequential(local_cells[id].next, local_footprint,
                                   local_board, local_cells, n);
      } else {
        /* if area is greater than or equal to best area, prune search */
#if VERBOSE > 0
        printf("T %d, %d\n", area, min_area);
        if (!benchmark) printf("T %d, %d\n", area, min_area);
#endif
      }
    _end:;
    }
  }
  return nn2;
}

#define max_depth 4

int add_cell_parallel(const int id, const int footprint[2],
                      const char board[SIZE][SIZE], const cell_t *cells,
                      const int n, int depth) {
  if (depth > max_depth) {
    return add_cell_sequential(id, footprint, board, cells, n);
  }

  int nn2 = 0;

  for (int i = 0; i < cells[id].n; i++) {
    int local_corners[SIZE][2];
    int nn = starts(id, i, local_corners, cells);

    nn2 += nn;

    for (int j = 0; j < nn; j++) {
      int corner_top = local_corners[j][0];
      int corner_lhs = local_corners[j][1];

      #pragma omp task firstprivate(id, i, j, depth, corner_top, corner_lhs, footprint, board, n) shared(cells)
      {
        cell_t *local_cells = malloc(sizeof(cell_t) * (n + 1));

        if (local_cells != NULL) {
          memcpy(local_cells, cells, sizeof(cell_t) * (n + 1));

          char local_board[SIZE][SIZE];
          int local_footprint[2];

          local_cells[id].top = corner_top;
          local_cells[id].bot =
              corner_top + local_cells[id].alt[i][0] - 1;
          local_cells[id].lhs = corner_lhs;
          local_cells[id].rhs =
              corner_lhs + local_cells[id].alt[i][1] - 1;

          memcpy(local_board, board, sizeof(local_board));

          if (lay_down(id, local_board, local_cells)) {
            local_footprint[0] =
                max(footprint[0], local_cells[id].bot + 1);
            local_footprint[1] =
                max(footprint[1], local_cells[id].rhs + 1);

            int area = local_footprint[0] * local_footprint[1];
            int best_area;

            #pragma omp atomic read
            best_area = min_area;

            if (area < best_area) {
              if (local_cells[id].next == 0) {
                
                #pragma omp critical
                {
                  if (area < min_area) {
                    min_area = area;
                    min_footprint[0] = local_footprint[0];
                    min_footprint[1] = local_footprint[1];
                    memcpy(best_board, local_board, sizeof(best_board));
                    visualization_publish(best_board, min_area, min_footprint);
                  }
                }
              } else {
                int child_count = add_cell_parallel(
                    local_cells[id].next, local_footprint,
                    local_board, local_cells, n, depth + 1);

                #pragma omp atomic update
                nn2 += child_count;
              }
            }
          }

          free(local_cells);
        }
      }
    }
  }

  #pragma omp taskwait

  return nn2;
}


typedef struct {
  implementation_t implementation;
  const char (*board)[SIZE];
  const int *footprint;
  const cell_t *cells;
  int n;
  double elapsed;
  int tasks;
  int threads;
} solver_context_t;

static double run_solver(void *data) {
  solver_context_t *context = data;
  const implementation_t implementation = context->implementation;
  const char (*board)[SIZE] = context->board;
  const int *footprint = context->footprint;
  const cell_t *cells = context->cells;
  const int n = context->n;
  const double start = omp_get_wtime();
  switch (implementation) {
  case SEQUENTIAL:
    add_cell_sequential(1, footprint, board, cells, n);
    context->threads = 1;
    context->tasks = add_cell_sequential(1, footprint, board, cells, n);
    break;
  case PARALLEL:
    #pragma omp parallel
    {
        #pragma omp single
        {
            context->threads = omp_get_num_threads();
            context->tasks = add_cell_parallel(
                1, footprint, board, cells, n, 0
            );
        }
    }
    break;
  }
  context->elapsed = omp_get_wtime() - start;
  return context->elapsed;
}

static void print_csv_field(const char *value) {
  const int quoted = strpbrk(value, ",\"\r\n") != NULL;
  if (quoted) putchar('"');
  for (; *value; value++) {
    if (*value == '"') putchar('"');
    putchar(*value);
  }
  if (quoted) putchar('"');
}

int main(int argc, char **argv) {
  int _return = EXIT_SUCCESS;
  implementation_t implementation = SEQUENTIAL;
  const char *input = NULL;
  const char *method = "sequential";
  int graphics = 0;

  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "-h") == 0) {
      usage(argv[0]);
      return EXIT_SUCCESS;
    }
    if (strcmp(argv[i], "-g") == 0) {
      graphics = 1;
    } else if (strcmp(argv[i], "-b") == 0) {
      benchmark = 1;
    } else if (strcmp(argv[i], "-i") == 0 && i + 1 < argc) {
      input = argv[++i];
    } else if (strcmp(argv[i], "-m") == 0 && i + 1 < argc) {
      method = argv[++i];

      if (strcmp(method, "sequential") == 0)
        implementation = SEQUENTIAL;
      else if (strcmp(method, "parallel") == 0)
        implementation = PARALLEL;
      else {
        fprintf(stderr, "Error: unknown implementation `%s'!\n", method);
        return EXIT_FAILURE;
      }
    } else {
      fprintf(stderr, "Error: invalid or incomplete option `%s'!\n", argv[i]);
      usage(argv[0]);
      return EXIT_FAILURE;
    }
  }

  if (benchmark && graphics) {
    fprintf(stderr, "Error: -b and -g are mutually exclusive!\n");
    return EXIT_FAILURE;
  }

#ifndef FLOORPLAN_GRAPHICS
  if (graphics) {
    fprintf(stderr, "Error: -g requires graphics support; rebuild with "
                    "-DFLOORPLAN_GRAPHICS=ON and SDL3 >= 3.2 installed.\n");
    return EXIT_FAILURE;
  }
#endif

  if (!input) {
    fprintf(stderr, "Error: Missing input file!\n");
    usage(argv[0]);
    return EXIT_FAILURE;
  }

  int solution = -1, n;
  cell_t *cells = NULL;

  /* read input file and initialize global minimum area */
  if (read_input(input, &n, &cells, &solution) != 0)
    return EXIT_FAILURE;

  min_area = SIZE * SIZE;

  /* footprint of initial board is zero */
  const char board[SIZE][SIZE] = {0};
  const int footprint[2] = {0};

  if (!benchmark) {
    printf("Computing floorplan for %d cells ... ", n);
    fflush(stdout);
  }

  solver_context_t context = {implementation, board, footprint, cells, n, 0, 0, 1};
#ifdef FLOORPLAN_GRAPHICS
  if (graphics) {
    if (visualization_run(cells, n, method, run_solver, &context) != 0) {
      free_cells(cells, n);
      return EXIT_FAILURE;
    }
  } else
#endif
  {
    run_solver(&context);
  }

  printf("done.\n");
  if (!benchmark) printf("done.\n");

  const int check = min_area == solution;
  if (!check) {
    _return = EXIT_FAILURE;
  }

  if (benchmark) {
    printf("%d,", context.threads);
    print_csv_field(input);
    printf(",%d,%d,%s,%s,%g\n", n, min_area,
           check ? "success" : "failure", method, context.elapsed);
  } else {
    printf("Number of cells  = %d\n", n);
    printf("Minimal area     = %d\n", min_area);
    printf("Result check     = %s\n", check ? "success" : "failure");
    printf("Implementation   = %s\n", method);
    printf("Computation time = %g s\n", context.elapsed);
    printf("Task count       = %d\n", context.tasks);

    /* write results */
    print_output();
  }

  free_cells(cells, n);

  return _return;
}

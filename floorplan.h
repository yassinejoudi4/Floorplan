#ifndef FLOORPLAN_H
#define FLOORPLAN_H

#define VERBOSE 0
#define SIZE 64
#define max(a, b) ((a > b) ? a : b)
#define min(a, b) ((a < b) ? a : b)

typedef enum {
  SEQUENTIAL,
  PARALLEL
} implementation_t;

typedef struct {
  int n;
  int **alt;
  int top;
  int bot;
  int lhs;
  int rhs;
  int left;
  int above;
  int next;
} cell_t;

extern int min_area;
extern char best_board[SIZE][SIZE];
extern int min_footprint[2];

void usage(const char *);
void free_cells(cell_t *, int);
int starts(int, int, int[SIZE][2], const cell_t *);
int lay_down(int id, char[SIZE][SIZE], const cell_t *);
int read_input(const char *, int *, cell_t **, int *);
void print_output();
int add_cell_sequential(int, const int[2], const char[SIZE][SIZE],
                        const cell_t *, int);
int add_cell_parallel(int, const int[2], const char[SIZE][SIZE],
                      const cell_t *, int);

#endif
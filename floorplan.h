#ifndef FLOORPLAN_H
#define FLOORPLAN_H

/* Niveau de verbosité : 0 = silencieux, >0 = affiche les traces de l'exploration */
#define VERBOSE 0
/* Côté du plateau carré (64 x 64 cases) */
#define SIZE 64
/* Macros max/min (attention : évaluent leurs arguments plusieurs fois,
   donc à éviter avec des effets de bord type i++) */
#define max(a, b) ((a > b) ? a : b)
#define min(a, b) ((a < b) ? a : b)

/* Mode d'exécution du solveur : version de référence ou version à paralléliser */
typedef enum {
  SEQUENTIAL,
  PARALLEL
} implementation_t;

/* Représente une cellule (un bloc rectangulaire) à placer sur le plateau */
typedef struct {
  int n;       /* nombre de formes (alternatives de dimensions) possibles */
  int **alt;   /* tableau des alternatives : alt[j][0] = nb de lignes, alt[j][1] = nb de colonnes */
  int top;     /* ligne du bord haut de la cellule une fois placée */
  int bot;     /* ligne du bord bas */
  int lhs;     /* colonne du bord gauche */
  int rhs;     /* colonne du bord droit */
  int left;    /* indice de la cellule voisine à gauche (-1 ou 0 selon le cas : pas de dépendance) */
  int above;   /* indice de la cellule voisine au-dessus (idem) */
  int next;    /* indice de la prochaine cellule à placer (0 = c'était la dernière) */
} cell_t;

/* Aire minimale trouvée jusqu'ici (variable globale partagée, définie dans le .c) */
extern int min_area;
/* Plateau correspondant à la meilleure solution trouvée */
extern char best_board[SIZE][SIZE];
/* Dimensions (lignes, colonnes) du rectangle englobant de la meilleure solution */
extern int min_footprint[2];

/* Affiche l'aide d'utilisation du programme */
void usage(const char *);
/* Libère toute la mémoire des cellules (alt[j], alt, puis le tableau) */
void free_cells(cell_t *, int);
/* Calcule les positions possibles du coin nord-ouest d'une cellule pour une forme donnée */
int starts(int, int, int[SIZE][2], const cell_t *);
/* Pose une cellule sur le plateau ; retourne 0 en cas de chevauchement, 1 sinon */
int lay_down(int id, char[SIZE][SIZE], const cell_t *);
/* Lit le fichier d'entrée : nombre de cellules, cellules, et solution attendue */
int read_input(const char *, int *, cell_t **, int *);
/* Affiche le meilleur plateau trouvé sous forme de caractères */
void print_output();
/* Exploration récursive (branch and bound) en version séquentielle */
int add_cell_sequential(int, const int[2], const char[SIZE][SIZE],
                        const cell_t *, int);
/* Même exploration, version à paralléliser */
int add_cell_parallel(int, const int[2], const char[SIZE][SIZE],
                      const cell_t *, int,int); /* ajout de int */

#endif
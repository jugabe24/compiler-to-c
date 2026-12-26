/* ************************************************************************
 ***
 ***  Fichero : dec_dat.c
 ***  Funcion : Implementacion de la biblioteca de arrays (ver dec_dat).
 ***            Se compila en la biblioteca estatica libdec_dat.a:
 ***               gcc -c dec_dat.c && ar rcs libdec_dat.a dec_dat.o
 ***
 ************************************************************************ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dec_dat"

static void errorEjecucion(const char *msg)
{
    fprintf(stderr, "\n*** Error de ejecucion: %s\n", msg);
    exit(EXIT_FAILURE);
}

/* ======================================================================
   Operaciones aritmeticas elemento a elemento.
   La misma operacion para int y float: se escribe una vez con una macro.
   ====================================================================== */

#define OPERA(T, x, op, y, res)                                          \
    switch (op) {                                                         \
        case '+': res = (x) + (y); break;                                 \
        case '-': res = (x) - (y); break;                                 \
        case '*': res = (x) * (y); break;                                 \
        case '/': if ((y) == 0) errorEjecucion("division por cero");      \
                  res = (x) / (y); break;                                 \
        default:  errorEjecucion("operador de array desconocido");        \
                  res = 0;                                                \
    }

#define FUNCIONES_ARITMETICAS(T, S)                                          \
void dd_opAA_##S(void *r, const void *a, char op, const void *b, int n)      \
{                                                                            \
    T *pr = r; const T *pa = a, *pb = b; int i;                              \
    for (i = 0; i < n; ++i) { OPERA(T, pa[i], op, pb[i], pr[i]) }           \
}                                                                            \
void dd_opAV_##S(void *r, const void *a, char op, T b, int n)                \
{                                                                            \
    T *pr = r; const T *pa = a; int i;                                       \
    for (i = 0; i < n; ++i) { OPERA(T, pa[i], op, b, pr[i]) }               \
}                                                                            \
void dd_opVA_##S(void *r, T a, char op, const void *b, int n)                \
{                                                                            \
    T *pr = r; const T *pb = b; int i;                                       \
    for (i = 0; i < n; ++i) { OPERA(T, a, op, pb[i], pr[i]) }               \
}                                                                            \
void dd_neg##S(void *r, const void *a, int n)                                \
{                                                                            \
    T *pr = r; const T *pa = a; int i;                                       \
    for (i = 0; i < n; ++i) pr[i] = -pa[i];                                  \
}                                                                            \
/* Producto matricial: a es f x k, b es k x c, r es f x c.                 \
   Se calcula en un auxiliar por si r coincide con a o con b. */            \
void dd_prodMat##S(void *r, const void *a, const void *b, int f, int k, int c)\
{                                                                            \
    const T *pa = a, *pb = b; int i, j, l;                                   \
    T *aux = malloc(sizeof(T) * (size_t) (f * c));                           \
    if (aux == NULL) errorEjecucion("sin memoria");                          \
    for (i = 0; i < f; ++i)                                                  \
        for (j = 0; j < c; ++j) {                                            \
            T s = 0;                                                         \
            for (l = 0; l < k; ++l) s += pa[i * k + l] * pb[l * c + j];      \
            aux[i * c + j] = s;                                              \
        }                                                                    \
    memcpy(r, aux, sizeof(T) * (size_t) (f * c));                            \
    free(aux);                                                               \
}

FUNCIONES_ARITMETICAS(int,   E)
FUNCIONES_ARITMETICAS(float, R)

/* ======================================================================
   Copia (asignacion entre arrays del mismo tipo y tamano).
   ====================================================================== */

void dd_copiaE(void *dst, const void *src, int n) { memmove(dst, src, sizeof(int)   * (size_t) n); }
void dd_copiaR(void *dst, const void *src, int n) { memmove(dst, src, sizeof(float) * (size_t) n); }
void dd_copiaC(void *dst, const void *src, int n) { memmove(dst, src, sizeof(char)  * (size_t) n); }
void dd_copiaB(void *dst, const void *src, int n) { memmove(dst, src, sizeof(int)   * (size_t) n); }

/* ======================================================================
   Mostrar: [1, 2, 3] o [[1, 2], [3, 4]]
   ====================================================================== */

#define FUNCION_MUESTRA(T, S, IMPRIME)                                       \
void dd_muestra##S(const void *a, int dim, int t1, int t2)                   \
{                                                                            \
    const T *p = a; int i, j;                                                \
    int filas = (dim == 2) ? t1 : 1, cols = (dim == 2) ? t2 : t1;            \
    if (dim == 2) printf("[");                                               \
    for (i = 0; i < filas; ++i) {                                            \
        printf(i ? ", [" : "[");                                             \
        for (j = 0; j < cols; ++j) {                                         \
            if (j) printf(", ");                                             \
            IMPRIME(p[i * cols + j]);                                        \
        }                                                                    \
        printf("]");                                                         \
    }                                                                        \
    if (dim == 2) printf("]");                                               \
}

#define IMPRIME_E(x) printf("%d", (x))
#define IMPRIME_R(x) printf("%g", (double) (x))
#define IMPRIME_C(x) printf("'%c'", (x))
#define IMPRIME_B(x) printf("%s", (x) ? "verdadero" : "falso")

FUNCION_MUESTRA(int,   E, IMPRIME_E)
FUNCION_MUESTRA(float, R, IMPRIME_R)
FUNCION_MUESTRA(char,  C, IMPRIME_C)
FUNCION_MUESTRA(int,   B, IMPRIME_B)

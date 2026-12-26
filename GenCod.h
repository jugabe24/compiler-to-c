/* ************************************************************************
 ***
 ***  Fichero : GenCod.h
 ***  Funcion : Generacion de codigo intermedio.
 ***
 ***  Se generan cuartetos escritos en C: cada expresion compuesta se
 ***  descompone en operaciones simples (unarias o binarias) cuyo resultado
 ***  se guarda en una variable temporal tempN, y cada sentencia de control
 ***  (si, mientras, evaluar) se traduce con etiquetas y saltos (goto).
 ***
 ***  Cada simbolo sintetiza dos atributos nuevos (ver TS.h):
 ***    lugar  : donde queda su valor (variable, constante o temporal).
 ***    codigo : el codigo generado, que se va concatenando hacia arriba.
 ***
 ***  Ficheros que se generan (en la carpeta de salida, por defecto salida/):
 ***    <fuente>.c : programa principal (variables globales + main).
 ***    dec_fun    : todos los subprogramas, ya sacados al nivel del
 ***                 programa principal.
 ***  Y se incluye la biblioteca de arrays "dec_dat", que esta en la carpeta del traductor.
 ***
 ************************************************************************ */

#ifndef GENCOD_H
#define GENCOD_H

#include "GestSem.h"

/* --- Temporales, etiquetas y control de flujo ------------------------ */

char *temporal(void);   /* "temp0", "temp1", ... (se declara con su tipo) */
char *etiqueta(void);   /* "etiqueta1", "etiqueta2", ...                  */

/* Etiquetas de una sentencia de control de flujo. Como las sentencias
   pueden ir anidadas, no basta con variables globales: se guarda una pila
   de descriptores (el del si/mientras/evaluar mas interno, en la cima). */
typedef struct {
    char *EtiquetaEntrada;     /* mientras: vuelta a evaluar la condicion  */
    char *EtiquetaSalida;      /* salida de la sentencia (romper)          */
    char *EtiquetaElse;        /* si: comienzo de la rama sino             */
    char *NombreVarControl;    /* evaluar: variable con el valor a comparar */
} descriptorDeInstrControl;

/* --- Bloques, declaraciones y subprogramas --------------------------- */
void      genAbrirBloque(int esCuerpo, int fun);
atributos genCerrarBloque(atributos vars, atributos sents);
atributos genDeclarador(atributos id);
void      genDeclaraSubprograma(void);
void      genPrograma(atributos id);

/* --- Utilidades para listas ------------------------------------------ */
atributos genVacio(void);
atributos genConcat(atributos a, atributos b);
int       numTemporales(void);
void      reponerTemporales(int n);

/* --- Expresiones (r es el $$ ya calculado por el analisis semantico) -- */
void genConstante(atributos *r, atributos cte);
void genVariable(atributos *r, atributos id);
void genIndexada(atributos *r, atributos id, atributos i1, atributos i2, int nIndices);
void genUnaria(atributos *r, int esNot, int op, atributos e);
void genBinaria(atributos *r, claseOperador c, int op, atributos a, atributos b);
void genAgregadoElem(atributos *r, atributos lista, atributos e, int primero);
void genAgregado(atributos *r, atributos lista);
atributos genArgumento(atributos lista, atributos e, int primero);
void genLlamada(atributos *r, atributos id, atributos args, int hayArgs);

/* --- Sentencias ------------------------------------------------------ */
atributos genAsignacion(atributos var, atributos e);
atributos genIncDec(atributos var, int op);
atributos genLeerVar(atributos var);
atributos genLeer(atributos lista);
atributos genSalidaExp(atributos e);
atributos genSalidaCadena(atributos cad);
atributos genMostrar(atributos lista);
atributos genRetornar(atributos e);
atributos genRomper(void);

void      genSiInicio(void);
atributos genSi(atributos cond, atributos s1, atributos s2, int hayElse);

void      genMientrasInicio(void);
atributos genMientras(atributos cond, atributos s);

void      genEvaluarInicio(atributos cond);
atributos genCuando(atributos cte, atributos sents);
atributos genEvaluar(atributos cond, atributos casos, atributos defecto);

/* --- Escritura de los ficheros generados (desde main.c) -------------- */
int genEscribir(const char *dirSalida, const char *fuente);

#endif

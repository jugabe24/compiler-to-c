/* ************************************************************************
 ***
 ***  Fichero : GestSem.h
 ***  Funcion : Acciones semanticas que se llaman desde Semantico.y
 ***            (gestion de la TS en declaraciones y bloques,
 ***            y comprobacion de tipos en expresiones y sentencias).
 ***
 ***  Idea general: cada expresion sintetiza en $$ su tipo (campos tipo,
 ***  dim, tam1, tam2 de "atributos"). Las funciones exp...() reciben los
 ***  atributos de los hijos, comprueban que el operador es compatible y
 ***  devuelven el tipo del resultado. Si hay un error devuelven DESCONOCIDO,
 ***  y cualquier operacion con un operando DESCONOCIDO no vuelve a informar
 ***  (asi un error no produce una cascada de mensajes).
 ***
 ************************************************************************ */

#ifndef GESTSEM_H
#define GESTSEM_H

#include "TS.h"

extern int errores_semanticos;   /* contador para el resumen de main.c  */
extern int traza_ts;             /* 1 => mostrar la TS al cerrar bloques */

void errorSemantico(const char *formato, ...);

/* --- Codigos de operador (atributo que pone el lexico) --------------- */
/* SUMARESTA: 0 '+', 1 '-'            MULTDIV: 0 '*', 1 '/', 2 '**'      */
/* RELACIONAL: 0 '<', 1 '>', 2 '<=', 3 '>='   IGUALDAD: 0 '==', 1 '!='   */
typedef enum { OP_SUMARESTA, OP_MULTDIV, OP_RELACIONAL, OP_IGUALDAD,
               OP_AND, OP_OR, OP_XOR } claseOperador;

/* --- 4. Gestion de la TS: bloques y declaraciones -------------------- */
void abrirBloque(void);                    /* '{' : marca (+ argumentos)   */
void cerrarBloque(void);                   /* '}' : vaciar hasta la marca  */
void fijarTipoDeclaracion(int atribTipo);  /* TIPO de la declaracion       */
void declararVariable(atributos id, int dim, atributos t1, atributos t2);
void declararSubprograma(atributos tipo, atributos id);
void declararParametro(atributos tipo, atributos id);
void finCabecera(void);
void errorEnCabecera(void);

/* --- 5. Uso de identificadores y expresiones ------------------------- */
atributos tipoConstante(atributos cte);
atributos tipoDesconocido(void);
atributos expVariable(atributos id);
atributos expIndexada(atributos id, atributos i1, atributos i2, int nIndices);
atributos expUnaria(int esNot, atributos e);
atributos expBinaria(claseOperador clase, int atribOp, atributos a, atributos b);

atributos agregadoInicio(atributos e);
atributos agregadoAnadir(atributos lista, atributos e);
atributos agregadoFin(atributos lista);

void      llamadaInicio(atributos id);
void      llamadaArgumento(atributos e);
atributos llamadaFin(void);
void      llamadasReiniciar(void);

/* --- Sentencias ------------------------------------------------------ */
void comprobarAsignacion(atributos var, atributos e);
void comprobarIncDec(atributos var);
void comprobarCondicion(atributos e, const char *sentencia);
void comprobarLeer(atributos var);
void comprobarRetornar(atributos e);
atributos tipoCuando(atributos cte);
atributos listaCuando(atributos lista, atributos c);
void comprobarEvaluar(atributos cond, atributos lista);

#endif

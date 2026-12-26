/* ************************************************************************
 ***
 ***  Fichero : TS.c
 ***  Funcion : Implementacion de la Tabla de Simbolos.
 ***
 ***  La TS es un array usado como pila:
 ***    - TOPE indica la ultima entrada usada; TS[0] no se usa, asi que
 ***      TOPE == 0 significa "TS vacia".
 ***    - Insertar = TOPE++ y rellenar TS[TOPE].
 ***    - Al entrar en un bloque se mete una MARCA; al salir se saca todo
 ***      hasta la marca (incluida).
 ***    - Los parametros formales van justo detras de su funcion y se quedan
 ***      en la TS mientras la funcion sea visible, para comprobar llamadas.
 ***
 ************************************************************************ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "TS.h"

entradaTS    TS[MAX_TS];
unsigned int TOPE          = 0;
unsigned int subProg       = 0;
unsigned int tipoTmp       = NO_ASIGNADO;
dtipo        tipoSubprog   = NO_ASIGNADO;
int          actualSubprog = -1;
unsigned int nParam        = 0;

/* ---------------------------------------------------------------------- */
/* Insercion y borrado basicos                                             */
/* ---------------------------------------------------------------------- */

int TS_InsertaEntrada(entradaTS e)
{
    if (TOPE + 1 >= MAX_TS) {
        fprintf(stderr, "[Linea %3d] *** Error: tabla de simbolos llena (%d entradas).\n",
                yylineno, MAX_TS);
        exit(EXIT_FAILURE);   /* TS llena: se aborta la compilacion. */
    }
    TS[++TOPE] = e;
    return (int) TOPE;
}

void TS_EliminaUltima(void)
{
    if (TOPE > 0)
        --TOPE;
}

void TS_VaciarHastaMarca(void)
{
    while (TOPE > 0 && TS[TOPE].entrada != MARCA)
        --TOPE;
    if (TOPE > 0)           /* se saca tambien la marca */
        --TOPE;
}

/* ---------------------------------------------------------------------- */
/* Busquedas                                                               */
/* Se recorre la pila desde el tope hacia abajo, asi se encuentra primero  */
/* la declaracion mas interna (la que oculta a las de bloques exteriores). */
/* Los PARAMETRO_FORMAL se saltan: no son identificadores activos (dentro  */
/* del cuerpo se usan sus copias como variables).                          */
/* ---------------------------------------------------------------------- */

static int activo(unsigned int i)
{
    return TS[i].entrada == VARIABLE || TS[i].entrada == SUBPROGRAMA;
}

int TS_Buscar(const char *nombre)
{
    unsigned int i;
    for (i = TOPE; i > 0; --i)
        if (activo(i) && strcmp(TS[i].nombre, nombre) == 0)
            return (int) i;
    return 0;
}

int TS_BuscarEnBloque(const char *nombre)
{
    unsigned int i;
    for (i = TOPE; i > 0 && TS[i].entrada != MARCA; --i)
        if (activo(i) && strcmp(TS[i].nombre, nombre) == 0)
            return (int) i;
    return 0;
}

int TS_BuscarVariable(const char *nombre)
{
    int i = TS_Buscar(nombre);
    return (i > 0 && TS[i].entrada == VARIABLE) ? i : 0;
}

int TS_BuscarSubprograma(const char *nombre)
{
    int i = TS_Buscar(nombre);
    return (i > 0 && TS[i].entrada == SUBPROGRAMA) ? i : 0;
}

/* ---------------------------------------------------------------------- */
/* Inserciones de cada tipo de entrada                                     */
/* ---------------------------------------------------------------------- */

static entradaTS nueva(tipoEntrada ent, const char *nombre, dtipo t)
{
    entradaTS e;
    e.entrada     = ent;
    e.nombre      = nombre ? strdup(nombre) : NULL;
    e.tipoDato    = t;
    e.tipoEstr    = 0;
    e.nParam      = 0;
    e.tam1        = 0;
    e.tam2        = 0;
    e.esArgumento = 0;
    e.cabeceraErronea = 0;
    return e;
}

int TS_InsertaMarca(void)
{
    return TS_InsertaEntrada(nueva(MARCA, NULL, NO_ASIGNADO));
}

int TS_InsertaVariable(const char *nombre, dtipo t, int dim, int tam1, int tam2)
{
    entradaTS e = nueva(VARIABLE, nombre, t);
    e.tipoEstr = (unsigned int) dim;
    e.tam1     = (unsigned int) tam1;
    e.tam2     = (unsigned int) tam2;
    return TS_InsertaEntrada(e);
}

int TS_InsertaSubprog(const char *nombre, dtipo t)
{
    return TS_InsertaEntrada(nueva(SUBPROGRAMA, nombre, t));
}

int TS_InsertaParamFormal(const char *nombre, dtipo t)
{
    return TS_InsertaEntrada(nueva(PARAMETRO_FORMAL, nombre, t));
}

void TS_ActualizaNParam(int indiceSubprog, unsigned int n)
{
    if (indiceSubprog > 0)
        TS[indiceSubprog].nParam = n;
}

/* ---------------------------------------------------------------------- */
/* Depuracion                                                              */
/* ---------------------------------------------------------------------- */

const char *TS_NombreTipo(dtipo t)
{
    switch (t) {
        case NO_ASIGNADO: return "no_asignado";
        case ENTERO:      return "entero";
        case FLOTANTE:    return "real";
        case CARACTER:    return "caracter";
        case BOOLEANO:    return "booleano";
        case MATRIZ:      return "matriz";
        case LISTA:       return "lista";
        case PILA:        return "pila";
        case CONJUNTO:    return "conjunto";
        default:          return "desconocido";
    }
}

void TS_ImprimirTipo(dtipo t)
{
    printf("%s", TS_NombreTipo(t));
}

void TS_MostrarTipoEntrada(unsigned int i)
{
    static const char *nombres[] = { "MARCA", "SUBPROGRAMA", "VARIABLE", "PARAM_FORMAL" };
    printf("%-12s", nombres[TS[i].entrada]);
}

void TS_MostrarEntrada(unsigned int i)
{
    printf("  %3u  ", i);
    TS_MostrarTipoEntrada(i);
    if (TS[i].entrada == MARCA) {
        printf("  ----------\n");
        return;
    }
    printf("  %-12s ", TS[i].nombre);
    TS_ImprimirTipo(TS[i].tipoDato);
    if (TS[i].tipoEstr == 1)
        printf("[%u]", TS[i].tam1);
    else if (TS[i].tipoEstr == 2)
        printf("[%u][%u]", TS[i].tam1, TS[i].tam2);
    if (TS[i].entrada == SUBPROGRAMA)
        printf("  (%u parametros)", TS[i].nParam);
    if (TS[i].esArgumento)
        printf("  (argumento)");
    if (TS[i].cabeceraErronea)
        printf("  (cabecera con error)");
    putchar('\n');
}

void TS_Imprimir(void)
{
    unsigned int i;
    printf("----- Tabla de simbolos (linea %d, TOPE=%u) -----\n", yylineno, TOPE);
    for (i = 1; i <= TOPE; ++i)
        TS_MostrarEntrada(i);
    printf("--------------------------------------------------\n");
}

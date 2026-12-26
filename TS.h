/* ************************************************************************
 ***
 ***  Fichero : TS.h
 ***  Funcion : Tipos de datos, Tabla de Simbolos (TS) y atributos de los
 ***            simbolos de la gramatica.
 ***
 ************************************************************************ */

#ifndef TS_H
#define TS_H

/* ----------------------------------------------------------------------
   1. Tipos de dato.
   El tipo estructurado del lenguaje es el ARRAY 1D/2D, asi que de MATRIZ,
   LISTA, PILA y CONJUNTO no se usa ninguno: un array se guarda como su TIPO
   BASE (ENTERO, FLOTANTE...) mas su numero de dimensiones (tipoEstr / dim) y
   sus tamanos. Asi la regla "mismo tipo base, dimension y tamano" se
   comprueba comparando esos campos.
   ---------------------------------------------------------------------- */
typedef enum {
    NO_ASIGNADO = 0,                  /* Tipo aun sin asignacion.            */
    ENTERO,                           /* Tipo basico entero.                 */
    FLOTANTE,                         /* Tipo basico flotante (real).        */
    CARACTER,                         /* Tipo basico caracter.               */
    BOOLEANO,                         /* Tipo basico booleano.               */
    MATRIZ, LISTA, PILA, CONJUNTO,    /* Tipos estructurados (no usados).    */
    DESCONOCIDO                       /* Tipo erroneo: evita errores en
                                         cascada (no se vuelve a informar). */
} dtipo;

/* ----------------------------------------------------------------------
   2. Tabla de simbolos: array gestionado como pila.
   ---------------------------------------------------------------------- */
typedef enum {
    MARCA = 0,          /* Marca de inicio de bloque.                       */
    SUBPROGRAMA,        /* Entrada de una funcion.                          */
    VARIABLE,           /* Entrada de una variable.                         */
    PARAMETRO_FORMAL    /* Parametro formal: va justo detras de su funcion
                           y NO es un identificador activo; solo sirve para
                           comprobar las llamadas.                          */
} tipoEntrada;

typedef struct {
    tipoEntrada  entrada;    /* Tipo de entrada (marca, variable, ...).          */
    char        *nombre;     /* Nombre de la variable o subprograma.             */
    dtipo        tipoDato;   /* Tipo (en un array, su tipo base).                */
    unsigned int tipoEstr;   /* 0 = no estructurado, 1 = array 1D, 2 = array 2D. */
    unsigned int nParam;     /* Numero de parametros, si es subprograma.         */
    /* Datos de los arrays y de los subprogramas:                            */
    unsigned int tam1;       /* Tamano de la 1a dimension (si es array).          */
    unsigned int tam2;       /* Tamano de la 2a dimension (si es array 2D).       */
    unsigned int esArgumento;/* 1 si es la copia de un argumento dentro del
                                cuerpo de su funcion (para el mensaje de error
                                "se declara uno de sus argumentos").             */
    unsigned int cabeceraErronea; /* 1 si la cabecera de esta funcion tuvo un
                                error sintactico: sus parametros no son fiables
                                y sus llamadas no se comprueban.                 */
} entradaTS;

#define MAX_TS 500           /* Maximo numero de entradas en la TS. */

/* Variables de gestion de la TS (definidas en TS.c). Aqui se declaran extern
   porque, si se definieran en el .h, cada .c que incluye TS.h tendria su
   propia copia y el enlazador daria "multiple definition of TS".          */
extern entradaTS    TS[MAX_TS];
extern unsigned int TOPE;           /* Indice de la ultima entrada usada (0 = vacia). */
extern unsigned int subProg;        /* 1 si el proximo bloque es el cuerpo de una funcion. */
extern unsigned int tipoTmp;        /* Tipo de la declaracion de variables en curso. */
extern dtipo        tipoSubprog;    /* Tipo que devuelve el subprograma en declaracion. */
extern int          actualSubprog;  /* Indice en la TS del subprograma en declaracion
                                       (-1 si la cabecera tenia un error sintactico). */
extern unsigned int nParam;         /* Numero de parametros del subprograma en declaracion. */
extern int          yylineno;       /* Linea actual (la mantiene flex). */

/* ----------------------------------------------------------------------
   Atributos de los simbolos terminales y no terminales.
   dim/tam1/tam2 estan porque en los arrays el tipo no basta: hace falta
   el numero de dimensiones y su tamano.
   ---------------------------------------------------------------------- */
typedef struct {
    int    atrib;       /* Atributo del token (TIPO: 0..3, operador, valor CTE)
                           o, en listas, numero de elementos.                  */
    char  *cadena;      /* Lexema (identificadores).                           */
    dtipo  tipo;        /* Tipo (en un array, su tipo base).                   */
    int    dim;         /* 0 = escalar, 1 = array 1D, 2 = array 2D.            */
    int    tam1, tam2;  /* Tamanos de las dimensiones.                         */
    /* Generacion de codigo intermedio: */
    char  *lugar;       /* Nombre donde queda el valor: variable, constante o
                           temporal (tempN) que guarda el resultado.           */
    char  *codigo;      /* Codigo generado (cuartetos en C), que se va
                           concatenando hacia arriba en el arbol.             */
} atributos;

#define YYSTYPE atributos

/* ----------------------------------------------------------------------
   3. Funciones de manejo de la TS (implementadas en TS.c).
   ---------------------------------------------------------------------- */
int  TS_InsertaEntrada(entradaTS e);                 /* Inserta (aborta si se llena). */
void TS_EliminaUltima(void);                         /* Saca la ultima entrada.       */
void TS_VaciarHastaMarca(void);                      /* Saca hasta la marca, incluida. */
int  TS_Buscar(const char *nombre);                  /* Identificador activo visible (variable o
                                                        subprograma); 0 si no existe.            */
int  TS_BuscarEnBloque(const char *nombre);          /* Igual, pero solo en el bloque actual.     */
int  TS_BuscarVariable(const char *nombre);          /* Solo variables.                           */
int  TS_BuscarSubprograma(const char *nombre);       /* Solo subprogramas.                        */
int  TS_InsertaMarca(void);
int  TS_InsertaVariable(const char *nombre, dtipo t, int dim, int tam1, int tam2);
int  TS_InsertaSubprog(const char *nombre, dtipo t);
int  TS_InsertaParamFormal(const char *nombre, dtipo t);
void TS_ActualizaNParam(int indiceSubprog, unsigned int n);

/* Depuracion: se activan con la opcion -t de ./traductor. */
const char *TS_NombreTipo(dtipo t);
void TS_MostrarEntrada(unsigned int i);
void TS_MostrarTipoEntrada(unsigned int i);
void TS_ImprimirTipo(dtipo t);
void TS_Imprimir(void);

#endif

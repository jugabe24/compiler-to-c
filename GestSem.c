/* ************************************************************************
 ***
 ***  Fichero : GestSem.c
 ***  Funcion : Implementacion de las acciones semanticas.
 ***
 ***  Comprobaciones:
 ***   - Todo identificador usado esta declarado y es visible (ambito).
 ***   - No se declara dos veces un nombre en el mismo bloque, ni un
 ***     argumento de una funcion dentro de su cuerpo.
 ***   - Asignacion: mismo tipo a ambos lados (en arrays: mismo tipo base,
 ***     dimension y tamano).
 ***   - Llamadas: numero, tipo y orden de los argumentos.
 ***   - Operadores compatibles con el tipo de sus operandos.
 ***   - Condiciones de si/mientras de tipo booleano.
 ***   - retornar dentro de una funcion y con el tipo de la funcion.
 ***  Tipado fuerte al estilo Pascal: no hay conversiones (entero + real
 ***  es un error).
 ***
 ************************************************************************ */

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "GestSem.h"

int errores_semanticos = 0;
int traza_ts           = 0;

/* ======================================================================
   Utilidades
   ====================================================================== */

void errorSemantico(const char *formato, ...)
{
    va_list args;
    fprintf(stderr, "[Linea %3d] *** Error semantico: ", yylineno);
    va_start(args, formato);
    vfprintf(stderr, formato, args);
    va_end(args);
    fputc('\n', stderr);
    ++errores_semanticos;
}

static atributos escalar(dtipo t)
{
    atributos a;
    memset(&a, 0, sizeof a);
    a.tipo = t;
    return a;
}

atributos tipoDesconocido(void)
{
    return escalar(DESCONOCIDO);
}

/* Texto de un tipo para los mensajes: "entero", "real[3]", "entero[2][2]". */
static const char *texto(atributos a)
{
    static char buf[4][48];
    static int  turno = 0;
    char *s = buf[turno = (turno + 1) % 4];
    if (a.dim == 1)
        snprintf(s, 48, "%s[%d]", TS_NombreTipo(a.tipo), a.tam1);
    else if (a.dim == 2)
        snprintf(s, 48, "%s[%d][%d]", TS_NombreTipo(a.tipo), a.tam1, a.tam2);
    else
        snprintf(s, 48, "%s", TS_NombreTipo(a.tipo));
    return s;
}

/* Tipo de una entrada de la TS como atributos. */
static atributos desdeTS(int i)
{
    atributos a = escalar(TS[i].tipoDato);
    a.dim    = (int) TS[i].tipoEstr;
    a.tam1   = (int) TS[i].tam1;
    a.tam2   = (int) TS[i].tam2;
    a.cadena = TS[i].nombre;
    return a;
}

static int mismoTipo(atributos a, atributos b)
{
    return a.tipo == b.tipo && a.dim == b.dim &&
           (a.dim < 1 || a.tam1 == b.tam1) &&
           (a.dim < 2 || a.tam2 == b.tam2);
}

static int esNumerico(dtipo t) { return t == ENTERO || t == FLOTANTE; }

/* El atributo de TIPO (0..3) que pone el lexico, a dtipo. */
static dtipo tipoDeToken(int atrib)
{
    switch (atrib) {
        case 0:  return ENTERO;
        case 1:  return FLOTANTE;
        case 2:  return CARACTER;
        case 3:  return BOOLEANO;
        default: return DESCONOCIDO;
    }
}

/* ======================================================================
   4. Bloques y declaraciones
   ====================================================================== */

/* Pila paralela a las marcas de la TS: para cada bloque abierto guarda el
   indice de la funcion de la que es cuerpo (SIN_FUNCION si es un bloque
   normal, FUNCION_ERRONEA si la cabecera tenia un error sintactico).
   Sirve para saber en un "retornar" a que funcion pertenece. */
#define SIN_FUNCION     (-1)
#define FUNCION_ERRONEA (-2)
#define MAX_BLOQUES     200
static int pilaBloques[MAX_BLOQUES];
static int nBloques = 0;

void abrirBloque(void)
{
    int fun = SIN_FUNCION;

    TS_InsertaMarca();

    /* Cuerpo de una funcion: sus parametros formales (justo detras de la
       entrada de la funcion) se copian como variables del bloque, asi se
       pueden usar dentro y no se pueden volver a declarar. */
    if (subProg) {
        fun = (actualSubprog > 0) ? actualSubprog : FUNCION_ERRONEA;
        if (actualSubprog > 0) {
            unsigned int k;
            for (k = 1; k <= TS[actualSubprog].nParam; ++k) {
                int i = TS_InsertaVariable(TS[actualSubprog + k].nombre,
                                           TS[actualSubprog + k].tipoDato, 0, 0, 0);
                TS[i].esArgumento = 1;
            }
        }
        subProg = 0;
    }

    if (nBloques < MAX_BLOQUES)
        pilaBloques[nBloques++] = fun;
}

void cerrarBloque(void)
{
    if (traza_ts)
        TS_Imprimir();
    TS_VaciarHastaMarca();
    if (nBloques > 0)
        --nBloques;
}

void fijarTipoDeclaracion(int atribTipo)
{
    tipoTmp = tipoDeToken(atribTipo);
}

/* Tamano de una dimension: debe ser una constante entera positiva. */
static int tamano(atributos cte)
{
    if (cte.tipo != ENTERO || cte.atrib <= 0) {
        errorSemantico("el tamano de un array debe ser una constante entera positiva");
        return 1;
    }
    return cte.atrib;
}

void declararVariable(atributos id, int dim, atributos t1, atributos t2)
{
    int i, tm1, tm2;

    i   = TS_BuscarEnBloque(id.cadena);
    tm1 = dim >= 1 ? tamano(t1) : 0;
    tm2 = dim >= 2 ? tamano(t2) : 0;

    if (i > 0) {
        if (TS[i].esArgumento)
            errorSemantico("'%s' es un argumento de la funcion y no se puede declarar en su cuerpo",
                           id.cadena);
        else
            errorSemantico("'%s' ya esta declarado en este bloque", id.cadena);
        return;
    }
    TS_InsertaVariable(id.cadena, (dtipo) tipoTmp, dim, tm1, tm2);
}

void declararSubprograma(atributos tipo, atributos id)
{
    if (TS_BuscarEnBloque(id.cadena) > 0)
        errorSemantico("'%s' ya esta declarado en este bloque", id.cadena);

    /* Se inserta igualmente, para poder analizar su cuerpo y sus llamadas. */
    tipoSubprog   = tipoDeToken(tipo.atrib);
    actualSubprog = TS_InsertaSubprog(id.cadena, tipoSubprog);
    nParam        = 0;
}

void declararParametro(atributos tipo, atributos id)
{
    unsigned int k;

    if (actualSubprog <= 0)
        return;
    for (k = 1; k <= nParam; ++k)
        if (strcmp(TS[actualSubprog + k].nombre, id.cadena) == 0)
            errorSemantico("argumento '%s' repetido en la cabecera de '%s'",
                           id.cadena, TS[actualSubprog].nombre);

    TS_InsertaParamFormal(id.cadena, tipoDeToken(tipo.atrib));
    TS_ActualizaNParam(actualSubprog, ++nParam);
}

/* Al terminar la cabecera: el siguiente bloque es el cuerpo de la funcion. */
void finCabecera(void)
{
    subProg = 1;
}

/* Cabecera con error sintactico: el cuerpo se analiza igual. Si el error
   llego despues del nombre, la funcion ya esta en la TS (con los parametros
   leidos hasta el error) y actualSubprog la sigue apuntando; si no, vale -1
   (se puso al leer 'funcion') y sus "retornar" no se comprueban.
   La funcion se marca como "cabecera con error": sus parametros pueden estar
   incompletos, asi que sus llamadas no se comprueban (si no, una llamada
   correcta daria un error falso de numero o tipo de argumentos). */
void errorEnCabecera(void)
{
    subProg = 1;
    if (actualSubprog > 0)
        TS[actualSubprog].cabeceraErronea = 1;
}

/* ======================================================================
   5. Expresiones
   ====================================================================== */

atributos tipoConstante(atributos cte)
{
    atributos a = escalar(cte.tipo);
    a.atrib = cte.atrib;
    return a;
}

/* Identificador usado como variable (sin indices). */
atributos expVariable(atributos id)
{
    int i = TS_Buscar(id.cadena);

    if (i == 0) {
        errorSemantico("identificador '%s' no declarado (o fuera de su ambito)", id.cadena);
        return tipoDesconocido();
    }
    if (TS[i].entrada == SUBPROGRAMA) {
        errorSemantico("'%s' es un subprograma, no una variable", id.cadena);
        return tipoDesconocido();
    }
    return desdeTS(i);
}

/* Acceso a un elemento: a[i] o a[i][j]. */
atributos expIndexada(atributos id, atributos i1, atributos i2, int nIndices)
{
    atributos v = expVariable(id);
    atributos r;

    if (v.tipo == DESCONOCIDO)
        return v;
    if (v.dim != nIndices) {
        if (v.dim == 0)
            errorSemantico("'%s' no es un array y se accede con indices", id.cadena);
        else
            errorSemantico("'%s' es un array de %d dimension(es) y se accede con %d indice(s)",
                           id.cadena, v.dim, nIndices);
        return tipoDesconocido();
    }
    if ((i1.tipo != DESCONOCIDO && !(i1.tipo == ENTERO && i1.dim == 0)) ||
        (nIndices == 2 && i2.tipo != DESCONOCIDO && !(i2.tipo == ENTERO && i2.dim == 0))) {
        errorSemantico("los indices de '%s' deben ser expresiones enteras", id.cadena);
        return tipoDesconocido();
    }
    r = escalar(v.tipo);   /* el elemento es del tipo base del array */
    r.cadena = id.cadena;
    return r;
}

/* Operadores unarios: '+'/'-' (numericos, tambien arrays numericos) y 'no'. */
atributos expUnaria(int esNot, atributos e)
{
    if (e.tipo == DESCONOCIDO)
        return e;
    if (esNot) {
        if (e.tipo != BOOLEANO || e.dim != 0) {
            errorSemantico("el operador 'no' necesita un booleano y se aplica a %s", texto(e));
            return tipoDesconocido();
        }
        return escalar(BOOLEANO);
    }
    if (!esNumerico(e.tipo)) {
        errorSemantico("el '+'/'-' unario necesita un valor numerico y se aplica a %s", texto(e));
        return tipoDesconocido();
    }
    e.cadena = NULL;
    return e;
}

static const char *nombreOp(claseOperador c, int op)
{
    static const char *sr[] = { "+", "-" };
    static const char *md[] = { "*", "/", "**" };
    static const char *rel[] = { "<", ">", "<=", ">=" };
    static const char *ig[] = { "==", "!=" };
    switch (c) {
        case OP_SUMARESTA:  return sr[op & 1];
        case OP_MULTDIV:    return md[op % 3];
        case OP_RELACIONAL: return rel[op & 3];
        case OP_IGUALDAD:   return ig[op & 1];
        case OP_AND:        return "y";
        case OP_OR:         return "o";
        default:            return "xo";
    }
}

/* Operadores aritmeticos con arrays:
     array OP array   (+ - * /)  mismo tipo base, dimension y tamano
     array OP valor   (+ - * /)  el valor es del tipo base
     valor OP array   (+ *)      solo suma y producto
     array ** array   producto matricial: 2D, columnas(A) == filas(B)  */
static atributos aritmetica(claseOperador c, int op, atributos a, atributos b)
{
    const char *s = nombreOp(c, op);
    atributos r;

    if (!esNumerico(a.tipo) || !esNumerico(b.tipo)) {
        errorSemantico("operador '%s' necesita valores enteros o reales y se aplica a %s y %s",
                       s, texto(a), texto(b));
        return tipoDesconocido();
    }
    if (a.tipo != b.tipo) {
        errorSemantico("operador '%s' con tipos incompatibles: %s y %s", s, texto(a), texto(b));
        return tipoDesconocido();
    }

    if (c == OP_MULTDIV && op == 2) {               /* ** */
        if (a.dim != 2 || b.dim != 2) {
            errorSemantico("el producto matricial '**' necesita dos arrays 2D (se tiene %s ** %s)",
                           texto(a), texto(b));
            return tipoDesconocido();
        }
        if (a.tam2 != b.tam1) {
            errorSemantico("producto matricial %s ** %s: las columnas del primero (%d) no coinciden "
                           "con las filas del segundo (%d)", texto(a), texto(b), a.tam2, b.tam1);
            return tipoDesconocido();
        }
        r = escalar(a.tipo);
        r.dim = 2; r.tam1 = a.tam1; r.tam2 = b.tam2;
        return r;
    }

    if (a.dim == 0 && b.dim == 0)                   /* valor OP valor */
        return escalar(a.tipo);

    if (a.dim > 0 && b.dim > 0) {                   /* array OP array */
        if (!mismoTipo(a, b)) {
            errorSemantico("operador '%s' entre arrays de distinta dimension o tamano: %s y %s",
                           s, texto(a), texto(b));
            return tipoDesconocido();
        }
        r = a; r.cadena = NULL;
        return r;
    }

    if (a.dim > 0) {                                /* array OP valor */
        r = a; r.cadena = NULL;
        return r;
    }

    /* valor OP array: solo '+' y '*' */
    if ((c == OP_SUMARESTA && op == 0) || (c == OP_MULTDIV && op == 0)) {
        r = b; r.cadena = NULL;
        return r;
    }
    errorSemantico("operador '%s': solo se permite array %s valor, no valor %s array (%s %s %s)",
                   s, s, s, texto(a), s, texto(b));
    return tipoDesconocido();
}

atributos expBinaria(claseOperador c, int op, atributos a, atributos b)
{
    const char *s = nombreOp(c, op);

    if (a.tipo == DESCONOCIDO || b.tipo == DESCONOCIDO)
        return tipoDesconocido();

    switch (c) {
        case OP_AND: case OP_OR: case OP_XOR:
            if (a.tipo != BOOLEANO || b.tipo != BOOLEANO || a.dim || b.dim) {
                errorSemantico("operador logico '%s' necesita booleanos y se aplica a %s y %s",
                               s, texto(a), texto(b));
                return tipoDesconocido();
            }
            return escalar(BOOLEANO);

        case OP_IGUALDAD:
            if (a.dim || b.dim || a.tipo != b.tipo) {
                errorSemantico("operador '%s' con tipos incompatibles: %s y %s", s, texto(a), texto(b));
                return tipoDesconocido();
            }
            return escalar(BOOLEANO);

        case OP_RELACIONAL:
            if (a.dim || b.dim || a.tipo != b.tipo || a.tipo == BOOLEANO) {
                errorSemantico("operador '%s' necesita dos valores del mismo tipo entero, real o "
                               "caracter y se aplica a %s y %s", s, texto(a), texto(b));
                return tipoDesconocido();
            }
            return escalar(BOOLEANO);

        default:
            return aritmetica(c, op, a, b);
    }
}

/* ----------------------------------------------------------------------
   Agregados [e1, e2, ...]: todos los elementos del mismo tipo.
   Elementos escalares -> array 1D; elementos array 1D -> array 2D
   (p. ej. [[1,2],[3,4]] es entero[2][2]).
   En la lista se acumula: tipo/dim/tam1 del primer elemento y en atrib
   el numero de elementos.
   ---------------------------------------------------------------------- */
atributos agregadoInicio(atributos e)
{
    atributos l = e;
    l.atrib  = 1;
    l.cadena = NULL;
    return l;
}

atributos agregadoAnadir(atributos lista, atributos e)
{
    if (lista.tipo != DESCONOCIDO && e.tipo != DESCONOCIDO && !mismoTipo(lista, e)) {
        errorSemantico("agregado con elementos de distinto tipo: %s y %s", texto(lista), texto(e));
        lista.tipo = DESCONOCIDO;
    }
    if (e.tipo == DESCONOCIDO)
        lista.tipo = DESCONOCIDO;
    lista.atrib++;
    return lista;
}

atributos agregadoFin(atributos lista)
{
    atributos r;
    if (lista.tipo == DESCONOCIDO)
        return tipoDesconocido();
    if (lista.dim == 2) {
        errorSemantico("agregado de arrays 2D: solo se permiten arrays de 1 o 2 dimensiones");
        return tipoDesconocido();
    }
    r = escalar(lista.tipo);
    if (lista.dim == 0) {
        r.dim = 1; r.tam1 = lista.atrib;
    } else {
        r.dim = 2; r.tam1 = lista.atrib; r.tam2 = lista.tam1;
    }
    return r;
}

/* ----------------------------------------------------------------------
   Llamadas a funciones.
   Se usa una pila de llamadas abiertas porque puede haber llamadas dentro
   de los argumentos de otra: f(g(a), b). Cada argumento se compara, en
   cuanto se reduce, con el parametro formal de su posicion (TS[fun+n]).
   ---------------------------------------------------------------------- */
#define MAX_LLAMADAS 100
static struct { int fun; int nArgs; int danada; char *nombre; } llamadas[MAX_LLAMADAS];
static int nLlamadas = 0;

void llamadasReiniciar(void)
{
    nLlamadas = 0;
}

void llamadaInicio(atributos id)
{
    int i = TS_Buscar(id.cadena);
    int fun = 0;

    if (i == 0)
        errorSemantico("subprograma '%s' no declarado (o fuera de su ambito)", id.cadena);
    else if (TS[i].entrada != SUBPROGRAMA)
        errorSemantico("'%s' no es un subprograma y se usa como llamada", id.cadena);
    else
        fun = i;

    if (nLlamadas < MAX_LLAMADAS) {
        llamadas[nLlamadas].fun    = fun;
        llamadas[nLlamadas].nArgs  = 0;
        /* Funcion con la cabecera erronea: no se comprueban sus argumentos. */
        llamadas[nLlamadas].danada = (fun > 0 && TS[fun].cabeceraErronea);
        llamadas[nLlamadas].nombre = id.cadena;
        ++nLlamadas;
    }
}

void llamadaArgumento(atributos e)
{
    int fun, n;
    if (nLlamadas == 0)
        return;
    fun = llamadas[nLlamadas - 1].fun;
    n   = ++llamadas[nLlamadas - 1].nArgs;

    if (e.tipo == DESCONOCIDO) {          /* argumento erroneo: no se cuenta */
        llamadas[nLlamadas - 1].danada = 1;
        return;
    }
    if (fun > 0 && !TS[fun].cabeceraErronea && n <= (int) TS[fun].nParam) {
        atributos formal = desdeTS(fun + n);
        if (!mismoTipo(formal, e))
            errorSemantico("argumento %d de '%s': se esperaba %s y se pasa %s",
                           n, TS[fun].nombre, texto(formal), texto(e));
    }
}

atributos llamadaFin(void)
{
    int fun, n;
    if (nLlamadas == 0)
        return tipoDesconocido();
    --nLlamadas;
    fun = llamadas[nLlamadas].fun;
    n   = llamadas[nLlamadas].nArgs;

    if (fun == 0)
        return tipoDesconocido();
    if (!llamadas[nLlamadas].danada && n != (int) TS[fun].nParam) {
        errorSemantico("la llamada a '%s' tiene %d argumento(s) y se esperaban %u",
                       TS[fun].nombre, n, TS[fun].nParam);
    }
    return escalar(TS[fun].tipoDato);
}

/* ======================================================================
   Sentencias
   ====================================================================== */

void comprobarAsignacion(atributos var, atributos e)
{
    if (var.tipo == DESCONOCIDO || e.tipo == DESCONOCIDO)
        return;
    if (!mismoTipo(var, e))
        errorSemantico("asignacion a '%s': la variable es %s y la expresion es %s",
                       var.cadena ? var.cadena : "?", texto(var), texto(e));
}

void comprobarIncDec(atributos var)
{
    if (var.tipo == DESCONOCIDO)
        return;
    if (var.dim != 0 || !esNumerico(var.tipo))
        errorSemantico("'++'/'--' necesita una variable entera o real y '%s' es %s",
                       var.cadena ? var.cadena : "?", texto(var));
}

void comprobarCondicion(atributos e, const char *sentencia)
{
    if (e.tipo == DESCONOCIDO)
        return;
    if (e.tipo != BOOLEANO || e.dim != 0)
        errorSemantico("la condicion de '%s' debe ser booleana y es %s", sentencia, texto(e));
}

void comprobarLeer(atributos var)
{
    if (var.tipo != DESCONOCIDO && var.dim != 0)
        errorSemantico("leer: '%s' es un array; solo se pueden leer variables simples",
                       var.cadena ? var.cadena : "?");
}

void comprobarRetornar(atributos e)
{
    int k, fun = SIN_FUNCION;

    for (k = nBloques - 1; k >= 0; --k)       /* funcion mas interna abierta */
        if (pilaBloques[k] != SIN_FUNCION) {
            fun = pilaBloques[k];
            break;
        }

    if (fun == SIN_FUNCION) {
        errorSemantico("'retornar' fuera de un subprograma");
        return;
    }
    if (fun == FUNCION_ERRONEA || e.tipo == DESCONOCIDO)
        return;
    if (e.dim != 0 || e.tipo != TS[fun].tipoDato)
        errorSemantico("'retornar' en '%s': la funcion devuelve %s y la expresion es %s",
                       TS[fun].nombre, TS_NombreTipo(TS[fun].tipoDato), texto(e));
}

/* evaluar (e) { cuando CTE: ... }: la expresion debe ser entera o caracter
   y las constantes de los cuando, de ese mismo tipo. El tipo de los cuando
   se sintetiza en lista_cuando y se compara al final del evaluar. */
atributos tipoCuando(atributos cte)
{
    return escalar(cte.tipo);
}

atributos listaCuando(atributos lista, atributos c)
{
    if (lista.tipo != DESCONOCIDO && c.tipo != lista.tipo) {
        errorSemantico("'cuando' con constantes de distinto tipo (%s y %s)",
                       TS_NombreTipo(lista.tipo), TS_NombreTipo(c.tipo));
        lista.tipo = DESCONOCIDO;
    }
    return lista;
}

void comprobarEvaluar(atributos cond, atributos lista)
{
    if (cond.tipo == DESCONOCIDO)
        return;
    if (cond.dim != 0 || (cond.tipo != ENTERO && cond.tipo != CARACTER)) {
        errorSemantico("la expresion de 'evaluar' debe ser entera o caracter y es %s", texto(cond));
        return;
    }
    if (lista.tipo != DESCONOCIDO && lista.tipo != cond.tipo)
        errorSemantico("'evaluar' de tipo %s con constantes 'cuando' de tipo %s",
                       TS_NombreTipo(cond.tipo), TS_NombreTipo(lista.tipo));
}

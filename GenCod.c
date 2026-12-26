/* ************************************************************************
 ***
 ***  Fichero : GenCod.c
 ***  Funcion : Generacion de codigo intermedio en cuartetos.
 ***
 ***  Esquema general (traduccion dirigida por sintaxis):
 ***   - Cada expresion sintetiza "lugar" (donde queda su valor) y "codigo"
 ***     (las operaciones simples que lo calculan). Una operacion compuesta
 ***     genera:   codigo(E1) || codigo(E2) || "int tempN ;" ||
 ***               "tempN= lugar(E1) op lugar(E2) ;"
 ***   - Cada sentencia sintetiza su "codigo" y se traduce dentro de un
 ***     bloque { } propio. Al terminar una sentencia, el indice de los
 ***     temporales vuelve al valor que tenia al empezar (se pueden reusar
 ***     los nombres porque cada sentencia esta en su propio bloque).
 ***   - si / mientras / evaluar se traducen con etiquetas y goto, usando
 ***     una pila de descriptorDeInstrControl (pueden ir anidadas).
 ***   - Los subprogramas van al fichero dec_fun. Los anidados se sacan al
 ***     nivel del programa principal; ademas de sus parametros reciben,
 ***     por referencia, las variables de los subprogramas (y bloques) que
 ***     los abarcan, porque en su cuerpo se pueden usar.
 ***   - Los arrays (estructura de datos del lenguaje) se traducen a arrays
 ***     de C y sus operaciones a llamadas a la biblioteca dec_dat.
 ***
 ***  Si hay algun error (lexico, sintactico o semantico) no se genera nada:
 ***  todas las funciones comprueban hayErrores() antes de leer el codigo de
 ***  sus hijos (tras un error, algunos atributos no estan inicializados).
 ***
 ************************************************************************ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <sys/stat.h>
#include "GenCod.h"

extern int errores_lexicos;
extern int yynerrs;

static int hayErrores(void)
{
    return errores_lexicos > 0 || yynerrs > 0 || errores_semanticos > 0;
}

/* ======================================================================
   Cadenas: formato, concatenacion y sangrado
   ====================================================================== */

static char *fmt(const char *f, ...)
{
    va_list ap;
    int n;
    char *s;

    va_start(ap, f);
    n = vsnprintf(NULL, 0, f, ap);
    va_end(ap);
    s = malloc((size_t) n + 1);
    va_start(ap, f);
    vsnprintf(s, (size_t) n + 1, f, ap);
    va_end(ap);
    return s;
}

static const char *S(const char *s) { return s ? s : ""; }

static char *cat(const char *a, const char *b)
{
    return fmt("%s%s", S(a), S(b));
}

/* Una linea de etiqueta ("etiquetaN: ;") se deja en la columna 0. */
static int esLineaEtiqueta(const char *p)
{
    if (strncmp(p, "etiqueta", 8) != 0)
        return 0;
    p += 8;
    if (*p < '0' || *p > '9')
        return 0;
    while (*p >= '0' && *p <= '9')
        ++p;
    return *p == ':';
}

/* Sangra 3 espacios cada linea del codigo (salvo las etiquetas). */
static char *indentar(const char *codigo)
{
    const char *p = S(codigo);
    size_t lineas = 1, i = 0;
    char *r;

    for (const char *q = p; *q; ++q)
        if (*q == '\n')
            ++lineas;
    r = malloc(strlen(p) + 3 * lineas + 1);

    while (*p) {
        if (*p != '\n' && !esLineaEtiqueta(p)) {
            memcpy(r + i, "   ", 3);
            i += 3;
        }
        while (*p && *p != '\n')
            r[i++] = *p++;
        if (*p == '\n')
            r[i++] = *p++;
    }
    r[i] = '\0';
    return r;
}

/* Sentencia traducida dentro de su propio bloque. */
static char *envolver(const char *sentencia, const char *codigo)
{
    char *dentro = indentar(codigo);
    return fmt("{ // Inicio de sentencia %s.\n%s} // Fin de sentencia %s.\n",
               sentencia, dentro, sentencia);
}

static atributos conCodigo(char *codigo)
{
    atributos a;
    memset(&a, 0, sizeof a);
    a.codigo = codigo;
    return a;
}

atributos genVacio(void)
{
    return conCodigo(NULL);
}

atributos genConcat(atributos a, atributos b)
{
    if (hayErrores())
        return genVacio();
    return conCodigo(cat(a.codigo, b.codigo));
}

/* ======================================================================
   Tipos de C para cada tipo del lenguaje
   ====================================================================== */

static const char *tipoC(dtipo t)
{
    switch (t) {
        case FLOTANTE: return "float";
        case CARACTER: return "char";
        default:       return "int";      /* entero y booleano (0/1) */
    }
}

/* Sufijo de las funciones de dec_dat: E entero, R real, C caracter,
   B booleano. */
static char sufijo(dtipo t)
{
    switch (t) {
        case FLOTANTE: return 'R';
        case CARACTER: return 'C';
        case BOOLEANO: return 'B';
        default:       return 'E';
    }
}

static int numElementos(int dim, int t1, int t2)
{
    return dim == 2 ? t1 * t2 : (dim == 1 ? t1 : 1);
}

/* "int nombre", "int nombre[3]" o "int nombre[2][3]" */
static char *declaracionC(dtipo t, int dim, int t1, int t2, const char *nombre)
{
    if (dim == 1)
        return fmt("%s %s[%d]", tipoC(t), nombre, t1);
    if (dim == 2)
        return fmt("%s %s[%d][%d]", tipoC(t), nombre, t1, t2);
    return fmt("%s %s", tipoC(t), nombre);
}

/* "entero", "entero[3]" ... para los comentarios. */
static char *textoTipo(dtipo t, int dim, int t1, int t2)
{
    if (dim == 1)
        return fmt("%s[%d]", TS_NombreTipo(t), t1);
    if (dim == 2)
        return fmt("%s[%d][%d]", TS_NombreTipo(t), t1, t2);
    return fmt("%s", TS_NombreTipo(t));
}

/* Nombres que no se pueden usar tal cual en C: se les anade '_'. */
static char *nombreC(const char *nombre)
{
    static const char *reservados[] = {
        "auto", "break", "case", "char", "const", "continue", "default", "do",
        "double", "else", "enum", "extern", "float", "for", "goto", "if",
        "inline", "int", "long", "register", "restrict", "return", "short",
        "signed", "sizeof", "static", "struct", "switch", "typedef", "union",
        "unsigned", "void", "volatile", "while", "bool", "true", "false",
        "main", "printf", "scanf", "exit", "NULL", "malloc", "free", NULL };
    const char *p;
    int i;

    for (i = 0; reservados[i]; ++i)
        if (strcmp(nombre, reservados[i]) == 0)
            return fmt("%s_", nombre);
    /* tempN y etiquetaN son del traductor; dd_ es el prefijo de dec_dat. */
    if (strncmp(nombre, "temp", 4) == 0 || strncmp(nombre, "etiqueta", 8) == 0) {
        p = nombre + (nombre[0] == 't' ? 4 : 8);
        if (*p) {
            while (*p >= '0' && *p <= '9')
                ++p;
            if (*p == '\0')
                return fmt("%s_", nombre);
        }
    }
    if (strncmp(nombre, "dd_", 3) == 0)
        return fmt("%s_", nombre);
    return fmt("%s", nombre);
}

/* ======================================================================
   temporal(), etiqueta() y la pila de descriptores de control
   ====================================================================== */

static int nTemp = 0;
static int nEtiq = 0;

char *temporal(void)
{
    return fmt("temp%d", nTemp++);
}

char *etiqueta(void)
{
    return fmt("etiqueta%d", ++nEtiq);
}

int numTemporales(void)
{
    return nTemp;
}

/* Al terminar una sentencia se vuelve al indice que habia al empezar. */
void reponerTemporales(int n)
{
    nTemp = n;
}

#define MAX_CONTROL 200
static descriptorDeInstrControl pilaControl[MAX_CONTROL];
static int nControl = 0;

static descriptorDeInstrControl *apilarControl(void)
{
    descriptorDeInstrControl *d;
    if (nControl >= MAX_CONTROL) {
        fprintf(stderr, "*** Error: demasiadas sentencias de control anidadas.\n");
        exit(EXIT_FAILURE);
    }
    d = &pilaControl[nControl++];
    memset(d, 0, sizeof *d);
    return d;
}

static descriptorDeInstrControl desapilarControl(void)
{
    descriptorDeInstrControl d;
    memset(&d, 0, sizeof d);
    if (nControl > 0)
        d = pilaControl[--nControl];
    return d;
}

/* ======================================================================
   Informacion de cada variable y subprograma para generar codigo.
   Va en arrays paralelos a la TS (mismo indice), asi la TS no
   depende del generador. Se rellena en el momento en que la entrada se mete en la TS.
   ====================================================================== */

typedef struct {
    char *nombreC;    /* nombre en el codigo generado                     */
    int   duenio;     /* indice en la TS del subprograma en cuyo cuerpo se
                         declara (0 = programa principal)                  */
    int   global;     /* 1 si es del bloque del programa (variable global) */
} infoVariable;

typedef struct {
    char  *nombreC;   /* nombre en el codigo generado (unico)             */
    int    padre;     /* subprograma que lo abarca (0 = principal)         */
    int    nCap;      /* variables de los bloques que lo abarcan           */
    int   *cap;       /*   indices en la TS                                */
    char **capNombre; /*   nombre del parametro que las recibe            */
} infoSubprog;

static infoVariable infoVar[MAX_TS];
static infoSubprog  infoFun[MAX_TS];

/* Nombres de ambito global del programa generado (variables globales y
   funciones): no se pueden repetir. */
#define MAX_NOMBRES 1000
static char *usados[MAX_NOMBRES];
static int   nUsados = 0;

static int usado(const char *n)
{
    int i;
    for (i = 0; i < nUsados; ++i)
        if (strcmp(usados[i], n) == 0)
            return 1;
    return 0;
}

static void usar(char *n)
{
    if (nUsados < MAX_NOMBRES)
        usados[nUsados++] = n;
}

/* Pila de subprogramas cuyo cuerpo se esta traduciendo (contexto). */
#define MAX_ANID 200
static int pilaFun[MAX_ANID];
static int nFun = 0;

static int funActual(void)
{
    return nFun > 0 ? pilaFun[nFun - 1] : 0;
}

/* Nombre del parametro con el que el subprograma f recibe la variable k. */
static const char *capturaDe(int f, int k)
{
    int i;
    if (f <= 0)
        return NULL;
    for (i = 0; i < infoFun[f].nCap; ++i)
        if (infoFun[f].cap[i] == k)
            return infoFun[f].capNombre[i];
    return NULL;
}

/* Como se nombra la variable k dentro del subprograma que se esta
   traduciendo: directamente si es global o suya, y si es de un subprograma
   que lo abarca, a traves del parametro que la recibe: (*p) si es simple
   (se recibe un puntero) o p si es un array (en C ya es una referencia). */
static char *refVariable(int k)
{
    const char *c;
    if (infoVar[k].global || infoVar[k].duenio == funActual())
        return infoVar[k].nombreC;
    c = capturaDe(funActual(), k);
    if (c == NULL)
        return infoVar[k].nombreC;
    return TS[k].tipoEstr ? fmt("%s", c) : fmt("(*%s)", c);
}

/* Lo que hay que pasar en una llamada para que el subprograma llamado
   reciba la variable k por referencia. */
static char *pasoReferencia(int k)
{
    const char *c;
    if (infoVar[k].duenio == funActual() && !infoVar[k].global)
        return TS[k].tipoEstr ? fmt("%s", infoVar[k].nombreC)
                              : fmt("&%s", infoVar[k].nombreC);
    c = capturaDe(funActual(), k);
    return fmt("%s", c ? c : infoVar[k].nombreC);
}

/* ======================================================================
   Bloques y declaraciones
   ====================================================================== */

typedef enum { B_PROGRAMA, B_CUERPO, B_INTERNO } tipoBloque;

#define MAX_BLOQ 200
static struct { tipoBloque tipo; int fun; int tempGuardado; } pilaBloq[MAX_BLOQ];
static int nBloq = 0;

static char *nombrePrograma = NULL;
static char *codGlobales    = NULL;   /* declaraciones de variables globales */
static char *codMain        = NULL;   /* sentencias del programa principal   */
static char *codPrototipos  = NULL;   /* dec_fun: prototipos                 */
static char *codFunciones   = NULL;   /* dec_fun: definiciones               */
static int   numFunciones   = 0;

void genPrograma(atributos id)
{
    nombrePrograma = id.cadena;
}

/* Se llama justo despues de abrirBloque() (la marca ya esta en la TS). */
void genAbrirBloque(int esCuerpo, int fun)
{
    tipoBloque t = (nBloq == 0) ? B_PROGRAMA : (esCuerpo ? B_CUERPO : B_INTERNO);
    unsigned int i;

    if (nBloq >= MAX_BLOQ) {
        fprintf(stderr, "*** Error: demasiados bloques anidados.\n");
        exit(EXIT_FAILURE);
    }
    pilaBloq[nBloq].tipo = t;
    pilaBloq[nBloq].fun = fun;
    pilaBloq[nBloq].tempGuardado = nTemp;
    ++nBloq;

    if (t != B_CUERPO)
        return;

    /* Cuerpo de un subprograma: los temporales empiezan otra vez en 0 y
       sus argumentos (copiados como variables por abrirBloque) son suyos. */
    if (nFun < MAX_ANID)
        pilaFun[nFun++] = fun;
    nTemp = 0;
    if (fun <= 0)
        return;
    for (i = TOPE; i > 0 && TS[i].entrada != MARCA; --i)
        if (TS[i].entrada == VARIABLE && TS[i].esArgumento) {
            infoVar[i].nombreC = nombreC(TS[i].nombre);
            infoVar[i].duenio  = fun;
            infoVar[i].global  = 0;
        }
}

/* Cada variable declarada: se registra y se genera su declaracion en C. */
atributos genDeclarador(atributos id)
{
    int k = TS_BuscarEnBloque(id.cadena);

    if (k > 0 && TS[k].entrada == VARIABLE) {
        infoVar[k].nombreC = nombreC(TS[k].nombre);
        infoVar[k].duenio  = funActual();
        infoVar[k].global  = (nBloq == 1);
        if (infoVar[k].global)
            usar(infoVar[k].nombreC);
    }
    if (hayErrores() || k <= 0)
        return genVacio();
    return conCodigo(fmt("%s ;\n", declaracionC(TS[k].tipoDato, (int) TS[k].tipoEstr,
                                                (int) TS[k].tam1, (int) TS[k].tam2,
                                                infoVar[k].nombreC)));
}

/* Se llama en cuanto el subprograma entra en la TS: se le da un nombre
   unico en C y se apuntan las variables de los bloques que lo abarcan
   (todas las que hay en la TS por debajo de el y no son globales). */
void genDeclaraSubprograma(void)
{
    int f = actualSubprog, i, j, n;
    infoSubprog *inf;
    char *base;

    if (f <= 0)
        return;
    inf = &infoFun[f];
    inf->padre = funActual();

    base = nombreC(TS[f].nombre);
    if (usado(base) && inf->padre > 0)
        base = fmt("%s_%s", infoFun[inf->padre].nombreC, TS[f].nombre);
    if (usado(base)) {
        char *b;
        n = 2;
        do b = fmt("%s_%d", base, n++); while (usado(b));
        base = b;
    }
    inf->nombreC = base;
    usar(base);

    inf->nCap = 0;
    inf->cap = malloc(sizeof(int) * (size_t) f);
    inf->capNombre = malloc(sizeof(char *) * (size_t) f);
    for (i = 1; i < f; ++i) {
        const char *duenio;
        char *nom;
        if (TS[i].entrada != VARIABLE || infoVar[i].global || infoVar[i].nombreC == NULL)
            continue;
        duenio = infoVar[i].duenio > 0 ? TS[infoVar[i].duenio].nombre : "principal";
        nom = fmt("%s_%s", duenio, infoVar[i].nombreC);
        for (j = 0, n = 2; j < inf->nCap; ++j)       /* (si se repite) */
            if (strcmp(inf->capNombre[j], nom) == 0) {
                nom = fmt("%s_%s_%d", duenio, infoVar[i].nombreC, n++);
                j = -1;
            }
        inf->cap[inf->nCap] = i;
        inf->capNombre[inf->nCap] = nom;
        inf->nCap++;
    }
}

/* Cabecera en C: tipo nombre (variables de fuera..., parametros...) */
static char *cabeceraC(int f)
{
    infoSubprog *inf = &infoFun[f];
    char *params = NULL;
    unsigned int k;
    int i;

    for (i = 0; i < inf->nCap; ++i) {
        int v = inf->cap[i];
        char *p = TS[v].tipoEstr
                    ? declaracionC(TS[v].tipoDato, (int) TS[v].tipoEstr, (int) TS[v].tam1,
                                   (int) TS[v].tam2, inf->capNombre[i])
                    : fmt("%s *%s", tipoC(TS[v].tipoDato), inf->capNombre[i]);
        params = params ? fmt("%s, %s", params, p) : p;
    }
    for (k = 1; k <= TS[f].nParam; ++k) {
        char *p = fmt("%s %s", tipoC(TS[f + k].tipoDato), nombreC(TS[f + k].nombre));
        params = params ? fmt("%s, %s", params, p) : p;
    }
    return fmt("%s %s (%s)", tipoC(TS[f].tipoDato), inf->nombreC, params ? params : "void");
}

/* Comentario que describe el subprograma en dec_fun. */
static char *descripcion(int f)
{
    infoSubprog *inf = &infoFun[f];
    char *s, *params = NULL;
    unsigned int k;
    int i;

    s = fmt("/* ----------------------------------------------------------------------\n"
            "   Subprograma %s", TS[f].nombre);
    if (inf->padre > 0)
        s = fmt("%s  (declarado dentro de '%s')\n", s, TS[inf->padre].nombre);
    else if (inf->nCap > 0)
        s = fmt("%s  (declarado en un bloque del programa principal)\n", s);
    else
        s = fmt("%s  (declarado en el programa principal)\n", s);
    if (strcmp(inf->nombreC, TS[f].nombre) != 0)
        s = fmt("%s   Nombre en C   : %s (para que no coincida con otro)\n", s, inf->nombreC);
    s = fmt("%s   Devuelve      : %s\n", s, TS_NombreTipo(TS[f].tipoDato));
    for (k = 1; k <= TS[f].nParam; ++k) {
        char *p = fmt("%s %s", TS_NombreTipo(TS[f + k].tipoDato), TS[f + k].nombre);
        params = params ? fmt("%s, %s", params, p) : p;
    }
    s = fmt("%s   Parametros    : %s\n", s, params ? params : "ninguno");
    if (inf->nCap > 0) {
        s = fmt("%s   Anidamiento   : se saca al nivel del programa principal; ademas de\n"
                "                   sus parametros recibe, por referencia, las variables\n"
                "                   de los bloques que lo abarcan:\n", s);
        for (i = 0; i < inf->nCap; ++i) {
            int v = inf->cap[i];
            s = fmt("%s                     %-16s <- '%s' (%s, de %s)\n", s, inf->capNombre[i],
                    TS[v].nombre,
                    textoTipo(TS[v].tipoDato, (int) TS[v].tipoEstr, (int) TS[v].tam1, (int) TS[v].tam2),
                    infoVar[v].duenio > 0 ? TS[infoVar[v].duenio].nombre : "el programa principal");
        }
    }
    return fmt("%s   ---------------------------------------------------------------------- */\n", s);
}

atributos genCerrarBloque(atributos vars, atributos sents)
{
    tipoBloque t;
    int fun;
    atributos r = genVacio();

    if (nBloq == 0)
        return r;
    --nBloq;
    t   = pilaBloq[nBloq].tipo;
    fun = pilaBloq[nBloq].fun;

    if (!hayErrores()) {
        char *dentro = indentar(cat(vars.codigo, sents.codigo));
        if (t == B_PROGRAMA) {
            codGlobales = vars.codigo;
            codMain     = indentar(sents.codigo);
        } else if (t == B_CUERPO && fun > 0) {
            char *cab = cabeceraC(fun);
            codPrototipos = fmt("%s%s ;\n", S(codPrototipos), cab);
            codFunciones  = fmt("%s\n%s%s\n{ // Inicio del cuerpo de %s.\n%s} // Fin del cuerpo de %s.\n",
                                S(codFunciones), descripcion(fun), cab,
                                TS[fun].nombre, dentro, TS[fun].nombre);
            ++numFunciones;
        } else if (t == B_INTERNO) {
            r.codigo = fmt("{ // Traduccion inicio de bloque.\n%s} // Traduccion fin de bloque.\n",
                           dentro);
        }
    }

    if (t == B_CUERPO) {
        if (nFun > 0)
            --nFun;
        nTemp = pilaBloq[nBloq].tempGuardado;
    }
    return r;
}

/* ======================================================================
   Expresiones
   ====================================================================== */

/* "int temp3 ;", "int temp3[3] ;" ... con el tipo del resultado r. */
static char *declaraTemporal(atributos r, const char *t)
{
    return fmt("%s ;\n", declaracionC(r.tipo, r.dim, r.tam1, r.tam2, t));
}

void genConstante(atributos *r, atributos cte)
{
    if (hayErrores()) { r->codigo = r->lugar = NULL; return; }
    r->codigo = NULL;
    if (cte.tipo == BOOLEANO)
        r->lugar = fmt("%d", cte.atrib ? 1 : 0);    /* verdadero = 1, falso = 0 */
    else
        r->lugar = fmt("%s", S(cte.cadena));        /* el lexema: 3, 2.5, 'c'   */
}

void genVariable(atributos *r, atributos id)
{
    int k;
    if (hayErrores()) { r->codigo = r->lugar = NULL; return; }
    k = TS_Buscar(id.cadena);
    r->codigo = NULL;
    r->lugar  = refVariable(k);
}

/* a[i] y a[i][j]: primero el codigo de los indices; el lugar es el
   elemento (cuarteto de asignacion con indices: x= y[i]). */
void genIndexada(atributos *r, atributos id, atributos i1, atributos i2, int nIndices)
{
    int k;
    if (hayErrores()) { r->codigo = r->lugar = NULL; return; }
    k = TS_Buscar(id.cadena);
    if (nIndices == 1) {
        r->codigo = cat(NULL, i1.codigo);
        r->lugar  = fmt("%s[%s]", refVariable(k), S(i1.lugar));
    } else {
        r->codigo = cat(i1.codigo, i2.codigo);
        r->lugar  = fmt("%s[%s][%s]", refVariable(k), S(i1.lugar), S(i2.lugar));
    }
}

void genUnaria(atributos *r, int esNot, int op, atributos e)
{
    char *t;
    if (hayErrores()) { r->codigo = r->lugar = NULL; return; }

    if (!esNot && op == 0) {                 /* '+' unario: no hace nada */
        r->codigo = e.codigo;
        r->lugar  = e.lugar;
        return;
    }
    t = temporal();
    r->lugar = t;
    if (r->dim > 0)                          /* - array: dec_dat */
        r->codigo = fmt("%s%sdd_neg%c (%s, %s, %d) ;\n", S(e.codigo), declaraTemporal(*r, t),
                        sufijo(r->tipo), t, S(e.lugar), numElementos(r->dim, r->tam1, r->tam2));
    else
        r->codigo = fmt("%s%s%s= %s%s ;\n", S(e.codigo), declaraTemporal(*r, t), t,
                        esNot ? "!" : "- ", S(e.lugar));
}

static const char *operadorC(claseOperador c, int op)
{
    static const char *sr[]  = { "+", "-" };
    static const char *md[]  = { "*", "/", "**" };
    static const char *rel[] = { "<", ">", "<=", ">=" };
    static const char *ig[]  = { "==", "!=" };
    switch (c) {
        case OP_SUMARESTA:  return sr[op & 1];
        case OP_MULTDIV:    return md[op % 3];
        case OP_RELACIONAL: return rel[op & 3];
        case OP_IGUALDAD:   return ig[op & 1];
        case OP_AND:        return "&&";
        case OP_OR:         return "||";
        default:            return "!=";     /* xo entre booleanos (0/1) */
    }
}

void genBinaria(atributos *r, claseOperador c, int op, atributos a, atributos b)
{
    char *t, *previo, *op1;
    char suf;
    int n;

    if (hayErrores()) { r->codigo = r->lugar = NULL; return; }

    t = temporal();
    r->lugar = t;
    previo = fmt("%s%s%s", S(a.codigo), S(b.codigo), declaraTemporal(*r, t));

    if (r->dim == 0) {                                  /* x= y op z */
        r->codigo = fmt("%s%s= %s %s %s ;\n", previo, t, S(a.lugar), operadorC(c, op), S(b.lugar));
        return;
    }

    /* Operaciones con arrays: biblioteca dec_dat. */
    suf = sufijo(r->tipo);
    n   = numElementos(r->dim, r->tam1, r->tam2);
    op1 = fmt("'%s'", operadorC(c, op));
    if (c == OP_MULTDIV && op == 2)                     /* A ** B */
        r->codigo = fmt("%sdd_prodMat%c (%s, %s, %s, %d, %d, %d) ;\n", previo, suf, t,
                        S(a.lugar), S(b.lugar), a.tam1, a.tam2, b.tam2);
    else if (a.dim > 0 && b.dim > 0)                    /* array op array */
        r->codigo = fmt("%sdd_opAA_%c (%s, %s, %s, %s, %d) ;\n", previo, suf, t,
                        S(a.lugar), op1, S(b.lugar), n);
    else if (a.dim > 0)                                 /* array op valor */
        r->codigo = fmt("%sdd_opAV_%c (%s, %s, %s, %s, %d) ;\n", previo, suf, t,
                        S(a.lugar), op1, S(b.lugar), n);
    else                                                /* valor op array */
        r->codigo = fmt("%sdd_opVA_%c (%s, %s, %s, %s, %d) ;\n", previo, suf, t,
                        S(a.lugar), op1, S(b.lugar), n);
}

/* Elementos de un agregado [e1, e2, ...]: se concatena su codigo y se
   guardan sus lugares separados por '\x1f' (no aparece en el codigo). */
void genAgregadoElem(atributos *r, atributos lista, atributos e, int primero)
{
    if (hayErrores()) { r->codigo = r->lugar = NULL; return; }
    if (primero) {
        r->codigo = e.codigo;
        r->lugar  = e.lugar;
    } else {
        r->codigo = cat(lista.codigo, e.codigo);
        r->lugar  = fmt("%s\x1f%s", S(lista.lugar), S(e.lugar));
    }
}

/* [e1, ..., en]: un temporal array y una asignacion por elemento. Si los
   elementos son arrays 1D (agregado 2D), se copia cada fila. */
void genAgregado(atributos *r, atributos lista)
{
    char *t, *codigo, *lugares, *p, *sig;
    int i = 0;

    if (hayErrores()) { r->codigo = r->lugar = NULL; return; }
    t = temporal();
    codigo  = fmt("%s%s", S(lista.codigo), declaraTemporal(*r, t));
    lugares = fmt("%s", S(lista.lugar));
    for (p = lugares; p != NULL; p = sig, ++i) {
        sig = strchr(p, '\x1f');
        if (sig)
            *sig++ = '\0';
        if (r->dim == 1)
            codigo = fmt("%s%s[%d]= %s ;\n", codigo, t, i, p);
        else
            codigo = fmt("%sdd_copia%c (%s[%d], %s, %d) ;\n", codigo, sufijo(r->tipo), t, i, p, r->tam2);
    }
    r->codigo = codigo;
    r->lugar  = t;
}

/* Argumentos de una llamada: codigo concatenado y lugares "a, temp1". */
atributos genArgumento(atributos lista, atributos e, int primero)
{
    atributos r = genVacio();
    if (hayErrores())
        return r;
    if (primero) {
        r.codigo = e.codigo;
        r.lugar  = e.lugar;
    } else {
        r.codigo = cat(lista.codigo, e.codigo);
        r.lugar  = fmt("%s, %s", S(lista.lugar), S(e.lugar));
    }
    return r;
}

/* tempN= f (variables de fuera por referencia..., argumentos...) ; */
void genLlamada(atributos *r, atributos id, atributos args, int hayArgs)
{
    int f, i;
    char *lista = NULL, *t;

    if (hayErrores()) { r->codigo = r->lugar = NULL; return; }
    f = TS_Buscar(id.cadena);
    for (i = 0; i < infoFun[f].nCap; ++i) {
        char *p = pasoReferencia(infoFun[f].cap[i]);
        lista = lista ? fmt("%s, %s", lista, p) : p;
    }
    if (hayArgs)
        lista = lista ? fmt("%s, %s", lista, S(args.lugar)) : fmt("%s", S(args.lugar));

    t = temporal();
    r->lugar  = t;
    r->codigo = fmt("%s%s%s= %s (%s) ;\n", hayArgs ? S(args.codigo) : "", declaraTemporal(*r, t),
                    t, infoFun[f].nombreC, lista ? lista : "");
}

/* ======================================================================
   Sentencias simples
   ====================================================================== */

atributos genAsignacion(atributos var, atributos e)
{
    char *codigo;
    if (hayErrores())
        return genVacio();
    codigo = cat(var.codigo, e.codigo);
    if (var.dim > 0)      /* array = array: se copian todos los elementos */
        codigo = fmt("%sdd_copia%c (%s, %s, %d) ;\n", codigo, sufijo(var.tipo), S(var.lugar),
                     S(e.lugar), numElementos(var.dim, var.tam1, var.tam2));
    else
        codigo = fmt("%s%s= %s ;\n", codigo, S(var.lugar), S(e.lugar));
    return conCodigo(envolver("de asignacion", codigo));
}

atributos genIncDec(atributos var, int op)
{
    if (hayErrores())
        return genVacio();
    return conCodigo(envolver(op == 0 ? "de incremento" : "de decremento",
                              fmt("%s%s= %s %s 1 ;\n", S(var.codigo), S(var.lugar), S(var.lugar),
                                  op == 0 ? "+" : "-")));
}

/* Direccion de una variable para scanf: &x, &v[i] o p (si ya es puntero). */
static char *direccion(const char *lugar)
{
    size_t n = strlen(lugar);
    if (n > 3 && lugar[0] == '(' && lugar[1] == '*' && lugar[n - 1] == ')')
        return fmt("%.*s", (int) n - 3, lugar + 2);
    return fmt("&%s", lugar);
}

atributos genLeerVar(atributos var)
{
    const char *f;
    if (hayErrores())
        return genVacio();
    switch (var.tipo) {
        case FLOTANTE: f = "%f";  break;
        case CARACTER: f = " %c"; break;      /* el espacio salta blancos */
        default:       f = "%d";  break;
    }
    return conCodigo(fmt("%sscanf (\"%s\", %s) ;\n", S(var.codigo), f, direccion(S(var.lugar))));
}

atributos genLeer(atributos lista)
{
    if (hayErrores())
        return genVacio();
    return conCodigo(envolver("leer", lista.codigo));
}

atributos genSalidaExp(atributos e)
{
    char *p;
    if (hayErrores())
        return genVacio();
    if (e.dim > 0)
        p = fmt("dd_muestra%c (%s, %d, %d, %d) ;\n", sufijo(e.tipo), S(e.lugar), e.dim, e.tam1, e.tam2);
    else if (e.tipo == BOOLEANO)
        p = fmt("printf (\"%%s\", %s ? \"verdadero\" : \"falso\") ;\n", S(e.lugar));
    else
        p = fmt("printf (\"%s\", %s) ;\n",
                e.tipo == FLOTANTE ? "%g" : (e.tipo == CARACTER ? "%c" : "%d"), S(e.lugar));
    return conCodigo(cat(e.codigo, p));
}

atributos genSalidaCadena(atributos cad)
{
    if (hayErrores())
        return genVacio();
    return conCodigo(fmt("printf (\"%%s\", %s) ;\n", S(cad.cadena)));
}

atributos genMostrar(atributos lista)
{
    if (hayErrores())
        return genVacio();
    return conCodigo(envolver("mostrar", lista.codigo));
}

atributos genRetornar(atributos e)
{
    if (hayErrores())
        return genVacio();
    return conCodigo(envolver("retornar", fmt("%sreturn %s ;\n", S(e.codigo), S(e.lugar))));
}

/* romper: salto a la salida del mientras o evaluar mas interno. */
atributos genRomper(void)
{
    int k;
    if (hayErrores())
        return genVacio();
    for (k = nControl - 1; k >= 0; --k)
        if (pilaControl[k].EtiquetaEntrada || pilaControl[k].NombreVarControl)
            return conCodigo(fmt("goto %s ; // romper\n", pilaControl[k].EtiquetaSalida));
    return conCodigo(fmt("; // romper fuera de un mientras o evaluar: no hace nada\n"));
}

/* ======================================================================
   Sentencias de control de flujo
   ====================================================================== */

/* si (cond): se crea el descriptor con la etiqueta del else. La de salida
   solo hace falta si hay sino, y se crea al final. */
void genSiInicio(void)
{
    descriptorDeInstrControl *d = apilarControl();
    if (!hayErrores())
        d->EtiquetaElse = etiqueta();
}

/*   codigo(cond)
     if (!cond) goto EtiquetaElse ;
     S1
     goto EtiquetaSalida ;        (solo si hay sino)
   EtiquetaElse: ;
     S2
   EtiquetaSalida: ;                                                     */
atributos genSi(atributos cond, atributos s1, atributos s2, int hayElse)
{
    descriptorDeInstrControl d = desapilarControl();
    char *codigo;

    if (hayErrores())
        return genVacio();
    codigo = fmt("%sif (!%s) goto %s ;\n%s", S(cond.codigo), S(cond.lugar), d.EtiquetaElse,
                 S(s1.codigo));
    if (hayElse) {
        d.EtiquetaSalida = etiqueta();
        codigo = fmt("%sgoto %s ;\n%s: ;\n%s%s: ;\n", codigo, d.EtiquetaSalida, d.EtiquetaElse,
                     S(s2.codigo), d.EtiquetaSalida);
    } else {
        codigo = fmt("%s%s: ;\n", codigo, d.EtiquetaElse);
    }
    return conCodigo(envolver("si", codigo));
}

void genMientrasInicio(void)
{
    descriptorDeInstrControl *d = apilarControl();
    if (!hayErrores()) {
        d->EtiquetaEntrada = etiqueta();
        d->EtiquetaSalida  = etiqueta();
    }
}

/*  EtiquetaEntrada: ;
      codigo(cond)
      if (!cond) goto EtiquetaSalida ;
      S
      goto EtiquetaEntrada ;
    EtiquetaSalida: ;                                                    */
atributos genMientras(atributos cond, atributos s)
{
    descriptorDeInstrControl d = desapilarControl();
    if (hayErrores())
        return genVacio();
    return conCodigo(envolver("mientras",
        fmt("%s: ;\n%sif (!%s) goto %s ;\n%sgoto %s ;\n%s: ;\n", d.EtiquetaEntrada,
            S(cond.codigo), S(cond.lugar), d.EtiquetaSalida, S(s.codigo),
            d.EtiquetaEntrada, d.EtiquetaSalida)));
}

/* evaluar (e): la etiqueta de salida (destino de romper) y la variable de
   control se crean antes de traducir los cuando. */
void genEvaluarInicio(atributos cond)
{
    descriptorDeInstrControl *d = apilarControl();
    (void) cond;
    if (!hayErrores()) {
        d->EtiquetaSalida   = etiqueta();
        d->NombreVarControl = temporal();
    }
}

/*  if (control != CTE) goto siguiente ;
      sentencias
      goto EtiquetaSalida ;       (el romper del cuando)
    siguiente: ;                                                         */
atributos genCuando(atributos cte, atributos sents)
{
    descriptorDeInstrControl *d;
    char *sig;
    if (hayErrores() || nControl == 0)
        return genVacio();
    d = &pilaControl[nControl - 1];
    sig = etiqueta();
    return conCodigo(fmt("if (%s != %s) goto %s ;\n%sgoto %s ; // romper\n%s: ;\n",
                         d->NombreVarControl, S(cte.cadena), sig, S(sents.codigo),
                         d->EtiquetaSalida, sig));
}

atributos genEvaluar(atributos cond, atributos casos, atributos defecto)
{
    descriptorDeInstrControl d = desapilarControl();
    if (hayErrores())
        return genVacio();
    return conCodigo(envolver("evaluar",
        fmt("%s%s %s ;\n%s= %s ;\n%s%s%s: ;\n", S(cond.codigo), tipoC(cond.tipo),
            d.NombreVarControl, d.NombreVarControl, S(cond.lugar), S(casos.codigo),
            S(defecto.codigo), d.EtiquetaSalida)));
}

/* ======================================================================
   Escritura de los ficheros generados
   ====================================================================== */

static char *nombreBase(const char *fuente)
{
    const char *b = fuente ? strrchr(fuente, '/') : NULL;
    char *r, *punto;
    b = b ? b + 1 : (fuente ? fuente : "programa");
    r = fmt("%s", b);
    punto = strrchr(r, '.');
    if (punto && punto != r)
        *punto = '\0';
    return r;
}

int genEscribir(const char *dir, const char *fuente)
{
    FILE *f;
    char *base, *ruta;

    if (hayErrores())
        return 0;
    mkdir(dir, 0755);
    base = nombreBase(fuente);

    /* dec_fun: subprogramas */
    ruta = fmt("%s/dec_fun", dir);
    if ((f = fopen(ruta, "w")) == NULL) {
        fprintf(stderr, "Error: no se puede crear '%s'\n", ruta);
        return 0;
    }
    fprintf(f, "/* ************************************************************************\n"
               "   dec_fun: subprogramas del programa '%s' (fuente: %s).\n"
               "   Generado por el traductor. Se incluye en %s.c.\n"
               "   Todos los subprogramas estan al nivel del programa principal; los\n"
               "   que estaban anidados reciben ademas, por referencia, las variables\n"
               "   de los bloques que los abarcan.\n"
               "   ************************************************************************ */\n\n",
            S(nombrePrograma), fuente ? fuente : "entrada estandar", base);
    if (numFunciones == 0)
        fprintf(f, "/* El programa no tiene subprogramas. */\n");
    else
        fprintf(f, "/* Prototipos (un subprograma puede llamar a otro definido despues). */\n%s%s",
                codPrototipos, codFunciones);
    fclose(f);

    /* Programa principal */
    ruta = fmt("%s/%s.c", dir, base);
    if ((f = fopen(ruta, "w")) == NULL) {
        fprintf(stderr, "Error: no se puede crear '%s'\n", ruta);
        return 0;
    }
    fprintf(f, "/* ************************************************************************\n"
               "   Codigo intermedio (cuartetos en C) del programa '%s'.\n"
               "   Fuente: %s. Generado por el traductor.\n"
               "   ************************************************************************ */\n\n"
               "#include <stdio.h>\n"
               "#include \"dec_dat\"      /* biblioteca de arrays (estructura de datos) */\n\n"
               "/* Variables globales (bloque principal del programa) */\n%s\n"
               "#include \"dec_fun\"      /* subprogramas */\n\n"
               "int main (void)\n"
               "{ // Inicio del programa principal.\n%s"
               "   return 0 ;\n"
               "} // Fin del programa principal.\n",
            S(nombrePrograma), fuente ? fuente : "entrada estandar",
            codGlobales ? codGlobales : "/* (ninguna) */\n", S(codMain));
    fclose(f);
    return 1;
}

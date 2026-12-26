/* ************************************************************************
 ***
 ***  Fichero : Semantico.y
 ***  Funcion : Gramatica con atributos : la gramatica, con 5 producciones
 ***            de error para recuperarse, mas las acciones semanticas
 ***            entre llaves { ... }.
 ***
 ***  Cada accion hace primero las comprobaciones semanticas (GestSem.c) y
 ***  despues genera el codigo intermedio (funciones gen... de GenCod.c).
 ***
 ***  Recordatorio de Bison:
 ***    $$  = atributo del no terminal de la izquierda (lo que se sintetiza)
 ***    $n  = atributo del n-esimo simbolo de la parte derecha. Las acciones
 ***          "a mitad de regla" (mid-rule) tambien cuentan como simbolo.
 ***    Si una regla no tiene accion, Bison hace $$ = $1.
 ***  Todos los atributos son del tipo "atributos" (YYSTYPE, en TS.h).
 ***
 ************************************************************************ */

%{
#include <stdio.h>
#include <stdlib.h>
#include "GestSem.h"      /* incluye TS.h: atributos, YYSTYPE y la TS */
#include "GenCod.h"       /* generacion de codigo intermedio        */

int  yylex(void);
void yyerror(const char *s);
%}

%define parse.error verbose

%token T_PROGRAMA       257 "PROGRAMA"
%token T_INI_VARIABLES  258 "INI_VARIABLES"
%token T_FIN_VARIABLES  259 "FIN_VARIABLES"
%token T_TIPO           260 "TIPO"
%token T_FUNCION        261 "FUNCION"
%token T_RETORNAR       262 "RETORNAR"
%token T_SI             263 "SI"
%token T_SINO           264 "SINO"
%token T_MIENTRAS       265 "MIENTRAS"
%token T_LEER           266 "LEER"
%token T_MOSTRAR        267 "MOSTRAR"
%token T_EVALUAR        268 "EVALUAR"
%token T_CUANDO         269 "CUANDO"
%token T_DEFECTO        270 "DEFECTO"
%token T_ROMPER         271 "ROMPER"
%token T_CTE            272 "CTE"
%token T_CADENA         273 "CADENA"
%token T_IDENT          274 "IDENT"
%token T_SUMARESTA      275 "SUMARESTA"
%token T_MULTDIV        276 "MULTDIV"
%token T_IGUALDAD       277 "IGUALDAD"
%token T_RELACIONAL     278 "RELACIONAL"
%token T_OR             279 "OR"
%token T_XOR            280 "XOR"
%token T_AND            281 "AND"
%token T_NOT            282 "NOT"
%token T_ASIGNACION     283 "ASIGNACION"
%token T_INCDEC         284 "INCDEC"
%token T_PAR_IZQ        285 "PAR_IZQ"
%token T_PAR_DER        286 "PAR_DER"
%token T_LLAVE_IZQ      287 "LLAVE_IZQ"
%token T_LLAVE_DER      288 "LLAVE_DER"
%token T_CORCHETE_IZQ   289 "CORCHETE_IZQ"
%token T_CORCHETE_DER   290 "CORCHETE_DER"
%token T_COMA           291 "COMA"
%token T_PUNTO_COMA     292 "PUNTO_COMA"
%token T_DOS_PUNTOS     293 "DOS_PUNTOS"

%precedence ENTONCES
%precedence T_SINO

%left  T_OR
%left  T_XOR
%left  T_AND
%left  T_IGUALDAD
%left  T_RELACIONAL
%left  T_SUMARESTA
%left  T_MULTDIV
%precedence T_NOT UNARIO

%start programa

%%

programa
    : T_PROGRAMA T_IDENT bloque       { genPrograma($2); }
    ;

/* Al abrir un bloque se mete la marca en la TS (y, si es el cuerpo de una
   funcion, sus argumentos como variables); al cerrarlo se saca todo hasta
   la marca. */
/* Antes de abrirBloque() se mira si es el cuerpo de una funcion
   (abrirBloque pone subProg a 0). Al cerrar, el codigo del bloque se genera
   antes de sacar sus entradas de la TS (hacen falta para la cabecera). */
bloque
    : T_LLAVE_IZQ                     { int cuerpo = subProg, fun = actualSubprog;
                                        abrirBloque();
                                        genAbrirBloque(cuerpo, fun); }
      declar_variables declar_subprogs sentencias
      T_LLAVE_DER                     { $$ = genCerrarBloque($3, $5);
                                        cerrarBloque(); }
    ;

/* ---------------------------- Variables ---------------------------- */

declar_variables
    : T_INI_VARIABLES lista_declaraciones T_FIN_VARIABLES
                                      { $$ = $2; }
    | %empty                          { $$ = genVacio(); }
    ;

lista_declaraciones
    : lista_declaraciones declaracion { $$ = genConcat($1, $2); }
    | declaracion
    ;

/* El tipo va delante de los nombres: se guarda en tipoTmp y cada
   declarador lo usa al darse de alta en la TS. */
/* Si el tipo esta mal (p. ej. "re#al"), declaracion:error descarta la linea:
   sus variables NO se dan de alta y al usarlas saldra "no declarada", que es
   el error semantico esperado en este caso. */
declaracion
    : tipo lista_declaradores T_PUNTO_COMA
                                      { $$ = $2; }
    | error            /* declaracion mal: salta hasta el siguiente TIPO o fin_variables */
    ;

tipo
    : T_TIPO                          { fijarTipoDeclaracion($1.atrib); }
    ;

/* Las variables ya leidas antes del error siguen dadas de alta en la TS. */
lista_declaradores
    : lista_declaradores T_COMA declarador
                                      { $$ = genConcat($1, $3); }
    | declarador
    | error            /* lista de variables mal: sincroniza con la siguiente ',' de la linea */
    ;

declarador
    : T_IDENT                         { declararVariable($1, 0, $1, $1);
                                        $$ = genDeclarador($1); }
    | T_IDENT T_CORCHETE_IZQ T_CTE T_CORCHETE_DER
                                      { declararVariable($1, 1, $3, $3);
                                        $$ = genDeclarador($1); }
    | T_IDENT T_CORCHETE_IZQ T_CTE T_CORCHETE_DER T_CORCHETE_IZQ T_CTE T_CORCHETE_DER
                                      { declararVariable($1, 2, $3, $6);
                                        $$ = genDeclarador($1); }
    ;

/* --------------------------- Subprogramas -------------------------- */

declar_subprogs
    : declar_subprogs declar_subprog
    | %empty
    ;

declar_subprog
    : T_FUNCION                       { actualSubprog = -1; }
      cabecera_subprog bloque
    ;

/* La funcion entra en la TS en cuanto se lee su nombre (asi es visible en
   su propio cuerpo: recursividad), y cada parametro formal detras de ella. */
cabecera_subprog
    : T_TIPO T_IDENT                  { declararSubprograma($1, $2);
                                        genDeclaraSubprograma(); }
      T_PAR_IZQ parametros T_PAR_DER  { finCabecera(); }
    | error            /* cabecera mal: salta hasta el '{' del cuerpo, que se analiza */
                                      { errorEnCabecera(); }
    ;

parametros
    : lista_parametros
    | %empty
    ;

lista_parametros
    : lista_parametros T_COMA parametro
    | parametro
    ;

parametro
    : T_TIPO T_IDENT                  { declararParametro($1, $2); }
    ;

/* ---------------------------- Sentencias --------------------------- */

/* Cada lista de sentencias recuerda (en atrib) el indice de los
   temporales al empezar; al terminar cada sentencia se vuelve a el. */
sentencias
    : sentencias sentencia            { $$ = genConcat($1, $2); $$.atrib = $1.atrib;
                                        reponerTemporales($1.atrib); }
    | %empty                          { $$ = genVacio(); $$.atrib = numTemporales(); }
    ;

sentencia
    : bloque
    | variable T_ASIGNACION expresion T_PUNTO_COMA
                                      { comprobarAsignacion($1, $3);
                                        $$ = genAsignacion($1, $3); }
    | variable T_INCDEC T_PUNTO_COMA  { comprobarIncDec($1);
                                        $$ = genIncDec($1, $2.atrib); }
    | si_condicion sentencia %prec ENTONCES
                                      { $$ = genSi($1, $2, $2, 0); }
    | si_condicion sentencia T_SINO sentencia
                                      { $$ = genSi($1, $2, $4, 1); }
    | T_MIENTRAS                      { genMientrasInicio(); }
      condicion                       { comprobarCondicion($3, "mientras"); }
      sentencia                       { $$ = genMientras($3, $5); }
    | T_LEER T_PAR_IZQ lista_variables T_PAR_DER T_PUNTO_COMA
                                      { $$ = genLeer($3); }
    | T_MOSTRAR T_PAR_IZQ lista_salida T_PAR_DER T_PUNTO_COMA
                                      { $$ = genMostrar($3); }
    | T_EVALUAR condicion             { genEvaluarInicio($2); }
      T_LLAVE_IZQ lista_cuando defecto T_LLAVE_DER
                                      { comprobarEvaluar($2, $5);
                                        $$ = genEvaluar($2, $5, $6); }
    | T_RETORNAR expresion T_PUNTO_COMA
                                      { comprobarRetornar($2);
                                        $$ = genRetornar($2); }
    | T_ROMPER T_PUNTO_COMA           { $$ = genRomper(); }
    | error            /* se pierde como maximo esta sentencia */
                                      { llamadasReiniciar(); }
    ;

/* "si (cond)" se agrupa en un no terminal para comprobar la condicion
   nada mas leerla (asi el error sale en su linea). Con una accion a mitad
   de regla en las dos reglas del si habria un conflicto reduce/reduce. */
si_condicion
    : T_SI condicion                  { comprobarCondicion($2, "si");
                                        $$ = $2; genSiInicio(); }
    ;

condicion
    : T_PAR_IZQ expresion T_PAR_DER   { $$ = $2; }
    ;

lista_variables
    : lista_variables T_COMA variable { comprobarLeer($3);
                                        $$ = genConcat($1, genLeerVar($3)); }
    | variable                        { comprobarLeer($1);
                                        $$ = genLeerVar($1); }
    ;

lista_salida
    : lista_salida T_COMA elemento_salida
                                      { $$ = genConcat($1, $3); }
    | elemento_salida
    ;

elemento_salida
    : expresion                       { $$ = genSalidaExp($1); }
    | T_CADENA                        { $$ = genSalidaCadena($1); }
    ;

lista_cuando
    : lista_cuando cuando             { $$ = listaCuando($1, $2);
                                        $$.codigo = genConcat($1, $2).codigo; }
    | cuando
    ;

cuando
    : T_CUANDO T_CTE T_DOS_PUNTOS sentencias T_ROMPER T_PUNTO_COMA
                                      { $$ = tipoCuando($2);
                                        $$.codigo = genCuando($2, $4).codigo; }
    ;

defecto
    : T_DEFECTO T_DOS_PUNTOS sentencias
                                      { $$ = $3; }
    | %empty                          { $$ = genVacio(); }
    ;

/* --------------------------- Expresiones --------------------------- */
/* Cada expresion sintetiza en $$ su tipo (tipo base, dim, tamanos).     */

variable
    : T_IDENT                         { $$ = expVariable($1);
                                        genVariable(&$$, $1); }
    | T_IDENT T_CORCHETE_IZQ expresion T_CORCHETE_DER
                                      { $$ = expIndexada($1, $3, $3, 1);
                                        genIndexada(&$$, $1, $3, $3, 1); }
    | T_IDENT T_CORCHETE_IZQ expresion T_CORCHETE_DER T_CORCHETE_IZQ expresion T_CORCHETE_DER
                                      { $$ = expIndexada($1, $3, $6, 2);
                                        genIndexada(&$$, $1, $3, $6, 2); }
    ;

expresion
    : T_PAR_IZQ expresion T_PAR_DER   { $$ = $2; }
    | T_SUMARESTA expresion %prec UNARIO
                                      { $$ = expUnaria(0, $2);
                                        genUnaria(&$$, 0, $1.atrib, $2); }
    | T_NOT expresion                 { $$ = expUnaria(1, $2);
                                        genUnaria(&$$, 1, 0, $2); }
    | expresion T_OR         expresion { $$ = expBinaria(OP_OR,         $2.atrib, $1, $3);
                                         genBinaria(&$$, OP_OR,         $2.atrib, $1, $3); }
    | expresion T_XOR        expresion { $$ = expBinaria(OP_XOR,        $2.atrib, $1, $3);
                                         genBinaria(&$$, OP_XOR,        $2.atrib, $1, $3); }
    | expresion T_AND        expresion { $$ = expBinaria(OP_AND,        $2.atrib, $1, $3);
                                         genBinaria(&$$, OP_AND,        $2.atrib, $1, $3); }
    | expresion T_IGUALDAD   expresion { $$ = expBinaria(OP_IGUALDAD,   $2.atrib, $1, $3);
                                         genBinaria(&$$, OP_IGUALDAD,   $2.atrib, $1, $3); }
    | expresion T_RELACIONAL expresion { $$ = expBinaria(OP_RELACIONAL, $2.atrib, $1, $3);
                                         genBinaria(&$$, OP_RELACIONAL, $2.atrib, $1, $3); }
    | expresion T_SUMARESTA  expresion { $$ = expBinaria(OP_SUMARESTA,  $2.atrib, $1, $3);
                                         genBinaria(&$$, OP_SUMARESTA,  $2.atrib, $1, $3); }
    | expresion T_MULTDIV    expresion { $$ = expBinaria(OP_MULTDIV,    $2.atrib, $1, $3);
                                         genBinaria(&$$, OP_MULTDIV,    $2.atrib, $1, $3); }
    | T_IDENT T_PAR_IZQ T_PAR_DER     { llamadaInicio($1); $$ = llamadaFin();
                                        genLlamada(&$$, $1, $1, 0); }
    | T_IDENT T_PAR_IZQ               { llamadaInicio($1); }
      argumentos T_PAR_DER            { $$ = llamadaFin();
                                        genLlamada(&$$, $1, $4, 1); }
    | variable
    | T_CTE                           { $$ = tipoConstante($1);
                                        genConstante(&$$, $1); }
    | T_CORCHETE_IZQ expresiones T_CORCHETE_DER
                                      { $$ = agregadoFin($2);
                                        genAgregado(&$$, $2); }
    | error            /* operando que falta o sobra: no se pierde la sentencia compuesta */
                                      { $$ = tipoDesconocido(); }
    ;

/* Argumentos de una llamada: cada uno se compara con el parametro formal
   de su posicion en cuanto se reduce. */
argumentos
    : argumentos T_COMA expresion     { llamadaArgumento($3);
                                        $$ = genArgumento($1, $3, 0); }
    | expresion                       { llamadaArgumento($1);
                                        $$ = genArgumento($1, $1, 1); }
    ;

/* Elementos de un agregado [e1, e2, ...]. */
expresiones
    : expresiones T_COMA expresion    { $$ = agregadoAnadir($1, $3);
                                        genAgregadoElem(&$$, $1, $3, 0); }
    | expresion                       { $$ = agregadoInicio($1);
                                        genAgregadoElem(&$$, $1, $1, 1); }
    ;

%%

#include "lex.yy.c"

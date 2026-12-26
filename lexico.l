%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* TS.h define el tipo "atributos" y YYSTYPE, que hace falta ANTES de
   Semantico.tab.h (alli se declara "extern YYSTYPE yylval"). */
#include "TS.h"
#include "Semantico.tab.h"

/* Cada token deja en yylval sus atributos para el sintactico:
   ATR(n)  -> atributo entero (tipo, operador...)
   CTE(t,v)-> constante: su tipo (dtipo) y su valor entero (si lo tiene). */
#define ATR(n)    (yylval.atrib = (n))
#define CTE(t, v) (yylval.tipo = (t), yylval.atrib = (v), yylval.dim = 0, \
                   yylval.cadena = strdup(yytext))   /* lexema para el codigo */

int errores_lexicos = 0;   /* lo consulta main.c para el resumen final  */
int traza_lexico    = 0;   /* 1 => listado (lexema/token/atributo)  */
static int linea_inicio_comentario = 0;

static const char *nombre_token(int token);
static int emitir(int token, const char *atributo);
static void error_lexico(const char *mensaje);
%}

%option noyywrap yylineno nodefault
%x COMENTARIO

LETRA       [A-Za-z]
DIGITO      [0-9]
ID          {LETRA}({LETRA}|{DIGITO}|_)*
ENTERO      {DIGITO}+
REAL        {DIGITO}+\.{DIGITO}+
ESCAPE      \\[ntr0\\\'\"]
CARACTER    \'([^\'\\\n]|{ESCAPE})\'
CADENA      \"([^\"\\\n]|\\.)*\"

%%

 /* Espacios y comentarios: no producen token. */
[ \t\r\n]+                         ;
"//"[^\n]*                         ;
"/*"                               { linea_inicio_comentario = yylineno; BEGIN(COMENTARIO); }
<COMENTARIO>"*/"                   { BEGIN(INITIAL); }
<COMENTARIO>\n                     ;
<COMENTARIO>.                      ;
<COMENTARIO><<EOF>>                {
                                       fprintf(stderr,
                                           "[Linea %3d] *** Error lexico: comentario /* sin cerrar (iniciado en linea %d).\n",
                                           yylineno, linea_inicio_comentario);
                                       ++errores_lexicos;
                                       BEGIN(INITIAL);
                                       return 0;
                                    }

 /* Palabras reservadas. Se colocan antes del identificador. */
"programa"                          { return emitir(T_PROGRAMA, NULL); }
"variables"                         { return emitir(T_INI_VARIABLES, NULL); }
"fin_variables"                     { return emitir(T_FIN_VARIABLES, NULL); }

 /* Un solo token TIPO: el lexema concreto va como atributo. */
"entero"                            { ATR(0); return emitir(T_TIPO, "0 (entero)"); }
"real"                              { ATR(1); return emitir(T_TIPO, "1 (real)"); }
"caracter"                          { ATR(2); return emitir(T_TIPO, "2 (caracter)"); }
"booleano"                          { ATR(3); return emitir(T_TIPO, "3 (booleano)"); }

"funcion"                           { return emitir(T_FUNCION, NULL); }
"retornar"                          { return emitir(T_RETORNAR, NULL); }
"si"                                { return emitir(T_SI, NULL); }
"sino"                              { return emitir(T_SINO, NULL); }
"mientras"                          { return emitir(T_MIENTRAS, NULL); }
"leer"                              { return emitir(T_LEER, NULL); }
"mostrar"                           { return emitir(T_MOSTRAR, NULL); }
"evaluar"                           { return emitir(T_EVALUAR, NULL); }
"cuando"                            { return emitir(T_CUANDO, NULL); }
"defecto"                           { return emitir(T_DEFECTO, NULL); }
"romper"                            { return emitir(T_ROMPER, NULL); }

 /* verdadero/falso son constantes booleanas, no dos tokens distintos. */
"verdadero"                         { CTE(BOOLEANO, 1); return emitir(T_CTE, "tipo=booleano, valor=verdadero"); }
"falso"                             { CTE(BOOLEANO, 0); return emitir(T_CTE, "tipo=booleano, valor=falso"); }

 /* Operadores: primero los de dos caracteres para hacer explícita la intención. */
"**"                                { ATR(2); return emitir(T_MULTDIV, "2 (producto_matricial)"); }
"++"                                { ATR(0); return emitir(T_INCDEC, "0 (incremento)"); }
"--"                                { ATR(1); return emitir(T_INCDEC, "1 (decremento)"); }
"=="                                { ATR(0); return emitir(T_IGUALDAD, "0 (igual)"); }
"!="                                { ATR(1); return emitir(T_IGUALDAD, "1 (distinto)"); }
"<="                                { ATR(2); return emitir(T_RELACIONAL, "2 (menor_igual)"); }
">="                                { ATR(3); return emitir(T_RELACIONAL, "3 (mayor_igual)"); }

"+"                                 { ATR(0); return emitir(T_SUMARESTA, "0 (suma)"); }
"-"                                 { ATR(1); return emitir(T_SUMARESTA, "1 (resta)"); }
"*"                                 { ATR(0); return emitir(T_MULTDIV, "0 (producto)"); }
"/"                                 { ATR(1); return emitir(T_MULTDIV, "1 (division)"); }
"<"                                 { ATR(0); return emitir(T_RELACIONAL, "0 (menor)"); }
">"                                 { ATR(1); return emitir(T_RELACIONAL, "1 (mayor)"); }
"="                                 { return emitir(T_ASIGNACION, NULL); }

 /* Operadores lógicos separados por precedencia. */
"o"                                 { return emitir(T_OR, NULL); }
"xo"                                { return emitir(T_XOR, NULL); }
"y"                                 { return emitir(T_AND, NULL); }
"no"                                { return emitir(T_NOT, NULL); }

 /* Separadores. */
"("                                 { return emitir(T_PAR_IZQ, NULL); }
")"                                 { return emitir(T_PAR_DER, NULL); }
"{"                                 { return emitir(T_LLAVE_IZQ, NULL); }
"}"                                 { return emitir(T_LLAVE_DER, NULL); }
"["                                 { return emitir(T_CORCHETE_IZQ, NULL); }
"]"                                 { return emitir(T_CORCHETE_DER, NULL); }
","                                 { return emitir(T_COMA, NULL); }
";"                                 { return emitir(T_PUNTO_COMA, NULL); }
":"                                 { return emitir(T_DOS_PUNTOS, NULL); }

 /* Errores frecuentes que interesa capturar como un único lexema. */
{DIGITO}+\.{DIGITO}+\.{DIGITO}+(\.{DIGITO}+)* {
                                       error_lexico("constante real con mas de un punto decimal");
                                    }
{DIGITO}+\.                         { error_lexico("constante real sin parte decimal"); }
\.{DIGITO}+                          { error_lexico("constante real sin parte entera"); }
{DIGITO}+{LETRA}({LETRA}|{DIGITO}|_)* {
                                       error_lexico("identificador no valido: debe comenzar por una letra");
                                    }
_({LETRA}|{DIGITO}|_)*               {
                                       error_lexico("identificador no valido: debe comenzar por una letra");
                                    }

 /* Constantes: un único token T_CTE con el tipo como atributo. */
{REAL}                               {
                                       char atributo[256];
                                       snprintf(atributo, sizeof atributo, "tipo=real, valor=%s", yytext);
                                       CTE(FLOTANTE, 0);
                                       return emitir(T_CTE, atributo);
                                    }
{ENTERO}                             {
                                       char atributo[256];
                                       snprintf(atributo, sizeof atributo, "tipo=entero, valor=%s", yytext);
                                       CTE(ENTERO, atoi(yytext));
                                       return emitir(T_CTE, atributo);
                                    }
{CARACTER}                           {
                                       char atributo[256];
                                       snprintf(atributo, sizeof atributo, "tipo=caracter, valor=%s", yytext);
                                       CTE(CARACTER, 0);
                                       return emitir(T_CTE, atributo);
                                    }
{CADENA}                             { yylval.cadena = strdup(yytext);   /* la cadena para mostrar */
                                       return emitir(T_CADENA, yytext); }

 /* Cadenas/caracteres mal cerrados o caracteres con longitud distinta de uno. */
\'([^\'\\\n]|\\.)*\'           { error_lexico("constante de caracter: debe contener exactamente un caracter"); }
\'([^\'\\\n]|\\.)*             { error_lexico("constante de caracter sin cerrar"); }
\"([^\"\\\n]|\\.)*           { error_lexico("cadena sin cerrar"); }

 /* Identificador: el lexema (copiado con strdup) es el atributo para la TS. */
{ID}                                 { yylval.cadena = strdup(yytext);  /* copia: yytext se reescribe */
                                       return emitir(T_IDENT, yytext); }

 /* Última regla: cualquier símbolo restante es un error léxico y se descarta. */
.                                    { error_lexico("simbolo no reconocido"); }

%%

static const char *nombre_token(int token)
{
    switch (token) {
        case T_PROGRAMA:      return "PROGRAMA";
        case T_INI_VARIABLES: return "INI_VARIABLES";
        case T_FIN_VARIABLES: return "FIN_VARIABLES";
        case T_TIPO:          return "TIPO";
        case T_FUNCION:       return "FUNCION";
        case T_RETORNAR:      return "RETORNAR";
        case T_SI:            return "SI";
        case T_SINO:          return "SINO";
        case T_MIENTRAS:      return "MIENTRAS";
        case T_LEER:          return "LEER";
        case T_MOSTRAR:       return "MOSTRAR";
        case T_EVALUAR:       return "EVALUAR";
        case T_CUANDO:        return "CUANDO";
        case T_DEFECTO:       return "DEFECTO";
        case T_ROMPER:        return "ROMPER";
        case T_CTE:           return "CTE";
        case T_CADENA:        return "CADENA";
        case T_IDENT:         return "IDENT";
        case T_SUMARESTA:     return "SUMARESTA";
        case T_MULTDIV:       return "MULTDIV";
        case T_IGUALDAD:      return "IGUALDAD";
        case T_RELACIONAL:    return "RELACIONAL";
        case T_OR:            return "OR";
        case T_XOR:           return "XOR";
        case T_AND:           return "AND";
        case T_NOT:           return "NOT";
        case T_ASIGNACION:    return "ASIGNACION";
        case T_INCDEC:        return "INCDEC";
        case T_PAR_IZQ:       return "PAR_IZQ";
        case T_PAR_DER:       return "PAR_DER";
        case T_LLAVE_IZQ:     return "LLAVE_IZQ";
        case T_LLAVE_DER:     return "LLAVE_DER";
        case T_CORCHETE_IZQ:  return "CORCHETE_IZQ";
        case T_CORCHETE_DER:  return "CORCHETE_DER";
        case T_COMA:          return "COMA";
        case T_PUNTO_COMA:    return "PUNTO_COMA";
        case T_DOS_PUNTOS:    return "DOS_PUNTOS";
        default:              return "TOKEN_DESCONOCIDO";
    }
}

static int emitir(int token, const char *atributo)
{
    if (!traza_lexico)
        return token;

    printf("[linea %3d] [%-20s] :: %-16s :: codigo=%d",
           yylineno, yytext, nombre_token(token), token);

    if (atributo != NULL)
        printf(" :: atrib=%s", atributo);

    putchar('\n');
    return token;
}

static void error_lexico(const char *mensaje)
{
    fprintf(stderr, "[Linea %3d] *** Error lexico: %s. Lexema=[%s]\n",
            yylineno, mensaje, yytext);
    ++errores_lexicos;
}

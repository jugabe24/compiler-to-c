/* ************************************************************************
 ***
 ***  Fichero : main.c
 ***  Funcion : Programa principal del traductor.
 ***            Si no hay ningun error, escribe
 ***            el codigo intermedio generado (opcion -o para la carpeta).
 ***
 ***  Uso: ./traductor [-l] [-t] [-o carpeta] [fichero_fuente]
 ***       -l  muestra el listado lexico.
 ***       -t  muestra la tabla de simbolos al cerrar cada bloque (para
 ***           depurar).
 ***       -o  carpeta donde se escriben <fuente>.c y dec_fun (por defecto,
 ***           "salida").
 ***
 ************************************************************************ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern FILE *yyin;
extern int   yylineno;
extern int   yynerrs;
extern int   errores_lexicos;
extern int   errores_semanticos;
extern int   traza_lexico;
extern int   traza_ts;

int yyparse(void);
int genEscribir(const char *dirSalida, const char *fuente);   /* GenCod.c */

/* ---------------------------------------------------------------------- */

void yyerror(const char *s)
{
    fprintf(stderr, "[Linea %3d] *** Error sintactico: %s\n", yylineno, s);
}

/* ---------------------------------------------------------------------- */

static FILE *abrir_entrada(const char *nombre)
{
    FILE *f;

    if (nombre == NULL) {
        printf("\nLeyendo entrada estandar.\n");
        return stdin;
    }

    f = fopen(nombre, "r");
    if (f == NULL) {
        fprintf(stderr, "Error: Archivo '%s' no encontrado\n", nombre);
        exit(EXIT_FAILURE);
    }

    return f;
}

/* ---------------------------------------------------------------------- */

int main(int argc, char *argv[])
{
    const char *fichero = NULL;
    const char *salida  = "salida";
    int i, resultado;

    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "-l") == 0)
            traza_lexico = 1;
        else if (strcmp(argv[i], "-t") == 0)
            traza_ts = 1;
        else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc)
            salida = argv[++i];
        else if (fichero == NULL)
            fichero = argv[i];
        else {
            fprintf(stderr, "Uso: %s [-l] [-t] [-o carpeta] [fichero_fuente]\n", argv[0]);
            return EXIT_FAILURE;
        }
    }

    /* Sin buffer: los listados (stdout) y los errores (stderr) salen
       intercalados en el orden real en que se producen. */
    setvbuf(stdout, NULL, _IONBF, 0);

    yyin = abrir_entrada(fichero);
    resultado = yyparse();

    if (yyin != stdin)
        fclose(yyin);

    /* sin errores, se escribe el codigo generado (sin mostrar nada). */
    if (resultado == 0 && yynerrs == 0 && errores_lexicos == 0 && errores_semanticos == 0)
        return genEscribir(salida, fichero) ? EXIT_SUCCESS : EXIT_FAILURE;

    fprintf(stderr, "\nAnalisis completado: %d error(es) lexico(s), %d error(es) sintactico(s), "
                    "%d error(es) semantico(s).\n",
            errores_lexicos, yynerrs, errores_semanticos);
    return EXIT_FAILURE;
}

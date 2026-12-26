# Makefile del traductor
#
#   make all                compila el traductor y la biblioteca de arrays
#   make ejecutar F=...     traduce, compila y ejecuta un programa
#   make prueba-biblioteca  prueba la biblioteca de arrays
#
# lex.yy.c NO se compila aparte: se incluye al final de Semantico.y.

CC     = gcc
CFLAGS = -Wall -g

# Carpeta donde el traductor deja el codigo generado (<fuente>.c y dec_fun).
SALIDA = salida
# Programa que se traduce con "make ejecutar" (se puede cambiar: make ejecutar F=...)
F      = ejemplos/factores_primos.txt

.SUFFIXES:

all:
	$(MAKE) clean
	$(MAKE) traductor biblioteca

traductor: Semantico.tab.o TS.o GestSem.o GenCod.o main.o
	$(CC) $(CFLAGS) -o traductor Semantico.tab.o TS.o GestSem.o GenCod.o main.o

Semantico.tab.o: Semantico.tab.c lex.yy.c GestSem.h GenCod.h TS.h
	$(CC) $(CFLAGS) -Wno-unused-function -c Semantico.tab.c

TS.o: TS.c TS.h
	$(CC) $(CFLAGS) -c TS.c

GestSem.o: GestSem.c GestSem.h TS.h
	$(CC) $(CFLAGS) -c GestSem.c

GenCod.o: GenCod.c GenCod.h GestSem.h TS.h
	$(CC) $(CFLAGS) -c GenCod.c

main.o: main.c
	$(CC) $(CFLAGS) -c main.c

Semantico.tab.c Semantico.tab.h: Semantico.y
	bison -t -v -d Semantico.y

lex.yy.c: lexico.l Semantico.tab.h TS.h
	flex lexico.l

# ---------------------------------------------------------------------------
# Biblioteca de arrays (dec_dat + dec_dat.c -> libdec_dat.a)
# ---------------------------------------------------------------------------
biblioteca: libdec_dat.a

dec_dat.o: dec_dat.c dec_dat
	$(CC) $(CFLAGS) -c dec_dat.c

libdec_dat.a: dec_dat.o
	ar rcs libdec_dat.a dec_dat.o
	@echo "Biblioteca libdec_dat.a creada. Funciones que contiene:"
	@nm -g --defined-only libdec_dat.a | grep ' T ' | sed 's/.* T /    /'

# Programa que prueba cada funcion de la biblioteca por separado.
prueba-biblioteca: libdec_dat.a
	$(CC) $(CFLAGS) -I. -o prueba_dec_dat tests/test_arrays.c -L. -ldec_dat
	./prueba_dec_dat

# ---------------------------------------------------------------------------
# Traducir, compilar y ejecutar
# ---------------------------------------------------------------------------
# Traduce F, compila el codigo generado con la biblioteca y lo ejecuta.
#   make ejecutar F=ejemplos/subprogramas.txt
ejecutar: traductor libdec_dat.a
	./traductor -o $(SALIDA) $(F)
	@echo "== Generados: $(SALIDA)/$$(basename $(F) .txt).c y $(SALIDA)/dec_fun"
	$(CC) -Wall -I. -o $(SALIDA)/programa $(SALIDA)/$$(basename $(F) .txt).c -L. -ldec_dat
	@echo "== Ejecucion:"
	@./$(SALIDA)/programa

clean:
	rm -f traductor semantico *.o *.a Semantico.tab.c Semantico.tab.h Semantico.output lex.yy.c
	rm -f prueba_dec_dat
	rm -rf $(SALIDA)

.PHONY: all biblioteca prueba-biblioteca ejecutar clean

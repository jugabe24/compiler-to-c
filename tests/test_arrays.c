/* Prueba de la biblioteca dec_dat (libdec_dat.a): llama a cada
   funcion por separado y comprueba el resultado.
   make prueba-biblioteca  (compila la biblioteca, este programa y lo ejecuta) */
#include <stdio.h>
#include <string.h>
#include "dec_dat"

static int ok = 0, fallos = 0;

static void comprueba(const char *que, int bien)
{
    printf("  %-48s %s\n", que, bien ? "OK" : "FALLO");
    if (bien) ++ok; else ++fallos;
}

#define IGUALES(a, b) (memcmp((a), (b), sizeof(a)) == 0)

int main(void)
{
    int a[3] = {1, 2, 3}, b[3] = {4, 5, 6}, r[3];
    float fa[2] = {1.5f, 3.0f}, fr[2];
    int m[2][3] = {{1, 2, 3}, {4, 5, 6}}, n[3][2] = {{1, 0}, {0, 1}, {1, 1}}, p[2][2];
    char c[3] = {'x', 'y', 'z'}, cr[3];
    int bo[2] = {1, 0}, br[2];

    printf("Prueba de la biblioteca dec_dat\n");
    { int e[3] = {5, 7, 9};    dd_opAA_E(r, a, '+', b, 3); comprueba("dd_opAA_E  [1,2,3] + [4,5,6] = [5,7,9]", IGUALES(r, e)); }
    { int e[3] = {4, 10, 18};  dd_opAA_E(r, a, '*', b, 3); comprueba("dd_opAA_E  [1,2,3] * [4,5,6] = [4,10,18]", IGUALES(r, e)); }
    { int e[3] = {-1, 0, 1};   dd_opAV_E(r, a, '-', 2, 3); comprueba("dd_opAV_E  [1,2,3] - 2 = [-1,0,1]", IGUALES(r, e)); }
    { int e[3] = {6, 3, 2};    int s[3] = {1, 2, 3}; dd_opVA_E(r, 6, '/', s, 3);
                               comprueba("dd_opVA_E  6 / [1,2,3] = [6,3,2]", IGUALES(r, e)); }
    { int e[3] = {-1, -2, -3}; dd_negE(r, a, 3);           comprueba("dd_negE    -[1,2,3] = [-1,-2,-3]", IGUALES(r, e)); }
    { int e[2][2] = {{4, 5}, {10, 11}}; dd_prodMatE(p, m, n, 2, 3, 2);
                               comprueba("dd_prodMatE (2x3) ** (3x2) = [[4,5],[10,11]]", IGUALES(p, e)); }
    { float e[2] = {3.0f, 6.0f}; dd_opAV_R(fr, fa, '*', 2.0f, 2); comprueba("dd_opAV_R  [1.5,3.0] * 2.0 = [3.0,6.0]", IGUALES(fr, e)); }
    { float e[2] = {3.0f, 6.0f}; dd_opAA_R(fr, fa, '+', fa, 2); comprueba("dd_opAA_R  [1.5,3.0] + [1.5,3.0]", IGUALES(fr, e)); }
    { float e[2] = {-1.5f, -3.0f}; dd_negR(fr, fa, 2);      comprueba("dd_negR    -[1.5,3.0]", IGUALES(fr, e)); }
    { dd_copiaE(r, b, 3);  comprueba("dd_copiaE  r = [4,5,6]", IGUALES(r, b)); }
    { dd_copiaC(cr, c, 3); comprueba("dd_copiaC  r = ['x','y','z']", IGUALES(cr, c)); }
    { dd_copiaB(br, bo, 2); comprueba("dd_copiaB  r = [verdadero,falso]", IGUALES(br, bo)); }
    { int t[2][3]; dd_copiaE(t, m, 6); comprueba("dd_copiaE  array 2D (6 elementos)", IGUALES(t, m)); }

    printf("Funciones de mostrar:\n  ");
    dd_muestraE(a, 1, 3, 0);  printf("   ");
    dd_muestraE(m, 2, 2, 3);  printf("\n  ");
    dd_muestraR(fa, 1, 2, 0); printf("   ");
    dd_muestraC(c, 1, 3, 0);  printf("   ");
    dd_muestraB(bo, 1, 2, 0); printf("\n");

    printf("%d correctas, %d fallidas\n", ok, fallos);
    return fallos != 0;
}

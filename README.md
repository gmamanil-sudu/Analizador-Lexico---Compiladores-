# Analizador léxico de LP

Proyecto grupal del curso de **Compiladores — Fase 4 (Analizador Semántico)**, desarrollado en **C++11**.

Integra las tres fases del compilador para el lenguaje LP: análisis léxico, análisis sintáctico y análisis semántico. Construye el AST y una tabla de símbolos con tipo, ancho, offset, contexto y categoría, y reporta errores con línea y columna.

## Integrantes

- Grecia Mamani 
- Angelica Huaman 
- Heydy Castillo

## Compilación y ejecución

Se necesita un compilador compatible con C++11, como `g++`. Estos comandos son para Windows (PowerShell). Si el archivo fuente tiene otro nombre, reemplazar `compilador_lp.cpp`.

```powershell
g++ -std=c++11 compilador/compilador_lp.cpp -o compilador_lp.exe
.\compilador_lp.exe pruebas\validos\valido_01_basico.lp
```

El programa recibe como argumento el archivo `.lp` a analizar. Sin argumento muestra el modo de uso.

En Linux o macOS:

```bash
g++ -std=c++11 compilador/compilador_lp.cpp -o compilador_lp
./compilador_lp pruebas/validos/valido_01_basico.lp
```

Para ejecutar todas las pruebas de una vez (Linux, macOS o Git Bash):

```bash
bash ejecutar_pruebas.sh
```

## Resultados

El programa muestra los resultados de cada fase en consola, en este orden: tokens, tabla de símbolos léxica, análisis sintáctico, análisis semántico, tabla de símbolos semántica y AST. También genera:

- **tokens.txt:** tokens reconocidos.
- **tabla_simbolos.txt:** identificadores y sus índices.
- **errores.txt:** errores léxicos o sintácticos encontrados.
- **ast.txt:** árbol sintáctico abstracto (queda vacío si el programa es rechazado).

Estos archivos se sobrescriben en cada ejecución. Si hay errores léxicos o sintácticos, el análisis se detiene antes de la fase semántica.

## Análisis semántico

Implementa el esquema de traducción de las reglas semánticas de LP:

- **Contexto y offset:** cada función inicia con `contexto = nombre` y `offset = 0`; `main` usa el contexto `main`. Tras registrar cada parámetro o variable, `offset = offset + ancho`.
- **Anchos:** `char` = 1, `boolean` = 1, `int` = 4, `float` = 8. Los arreglos usan `array(n, tipo)` con ancho `n × ancho del resto`.
- **Tabla de símbolos:** nombre, tipo, ancho, offset, contexto, categoría (variable, parámetro o función) y nivel de ámbito.
- **Conversiones:** `int → float` es implícita (genera un aviso); `float → int` se rechaza.

Reglas validadas:

| Código | Regla | Prueba |
|---|---|---|
| S1 | Variable usada debe estar declarada | `S1_variable_no_declarada.lp` |
| S2 | No repetir identificador en el mismo ámbito | `S2_declaracion_duplicada.lp` |
| S3 | Asignación con tipos compatibles | `S3_asignacion_incompatible.lp` |
| S4 | Aritmética con operandos numéricos | `S4_aritmetica_no_numerica.lp` |
| S5 | Operaciones lógicas con operandos booleanos | `S5_logica_no_booleana.lp` |
| S6 | Comparación entre tipos compatibles | `S6_comparacion_incompatible.lp` |
| S7 | Condición de `if` / `while` de tipo boolean | `S7_condicion_no_booleana.lp` |
| S8 | Índices de arreglo enteros | `S8_indice_no_entero.lp` |
| S9 | Llamadas: cantidad y tipos de argumentos | `S9_llamada_argumentos.lp` |
| S10 | `return` compatible con el tipo de retorno | `S10_return_incompatible.lp` |

El resultado final es `PROGRAMA SEMANTICAMENTE VALIDO` o `PROGRAMA SEMANTICAMENTE INVALIDO`. El análisis continúa tras un error para reportar varios.

## Estructura del repositorio

```
compilador/        código fuente (compilador_lp.cpp)
pruebas/validos/   programas que deben resultar válidos
pruebas/invalidos/ programas S1 a S10 que deben resultar inválidos
ejecutar_pruebas.sh
```


## Limitaciones conocidas

- No se puede asignar directamente a un elemento de arreglo (`v[i] = x;`); los elementos se leen en expresiones o se llenan con `scanf`.
- `func` se usa como sentencia (`func f();`) o como lado derecho completo de una asignación (`x = func f(a);`), no dentro de una expresión mayor.
- `main` no puede retornar un valor.

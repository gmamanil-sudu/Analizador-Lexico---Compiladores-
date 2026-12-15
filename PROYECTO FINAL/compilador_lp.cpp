#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <memory>

using namespace std;

// ============================================================
// ANALIZADOR LEXICO
// ============================================================
struct Token {
    string tipo;
    string lexema;
    int linea;
    int columna;
};

vector<string> nombresSimbolos;
vector<int> idsSimbolos;
int contadorId = 1;

int buscarOAgregarSimbolo(const string& nombre) {
    for (int i = 0; i < (int)nombresSimbolos.size(); i++) {
        if (nombresSimbolos[i] == nombre) return idsSimbolos[i];
    }
    nombresSimbolos.push_back(nombre);
    idsSimbolos.push_back(contadorId);
    return contadorId++;
}

vector<string> palabrasReservadasLP = {
    "char", "float", "int", "boolean", "void", "main", "func", "return",
    "if", "else", "while", "scanf", "println"
};

bool esPalabraReservadaLP(const string& palabra) {
    for (int i = 0; i < (int)palabrasReservadasLP.size(); i++)
        if (palabrasReservadasLP[i] == palabra) return true;
    return false;
}

bool esLetra(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool esDigito(char c) { return c >= '0' && c <= '9'; }
bool esLetraODigito(char c) { return esLetra(c) || esDigito(c); }

vector<Token> analizarLexico(const string& src) {
    vector<Token> salida;
    int linea = 1, columna = 1, i = 0;
    int n = (int)src.size();

    while (i < n) {
        char c = src[i];
        if (c == '\n') { linea++; columna = 1; i++; continue; }
        if (c == ' ' || c == '\t' || c == '\r') { columna++; i++; continue; }

        int lineaInicio = linea, columnaInicio = columna;

        if (esLetra(c)) {
            string palabra;
            while (i < n && esLetraODigito(src[i])) {
                palabra += src[i++]; columna++;
            }
            if (esPalabraReservadaLP(palabra))
                salida.push_back({palabra, palabra, lineaInicio, columnaInicio});
            else {
                buscarOAgregarSimbolo(palabra);
                salida.push_back({"ID", palabra, lineaInicio, columnaInicio});
            }
            continue;
        }

        if (esDigito(c)) {
            string numero;
            while (i < n && esDigito(src[i])) { numero += src[i++]; columna++; }
            if (i + 1 < n && src[i] == '.' && esDigito(src[i + 1])) {
                numero += src[i++]; columna++;
                while (i < n && esDigito(src[i])) { numero += src[i++]; columna++; }
                salida.push_back({"NUM_DEC", numero, lineaInicio, columnaInicio});
            } else salida.push_back({"NUM_INT", numero, lineaInicio, columnaInicio});
            continue;
        }

        if (c == '"') {
            i++; columna++;
            string texto;
            while (i < n && src[i] != '"' && src[i] != '\n') {
                texto += src[i++]; columna++;
            }
            if (i < n && src[i] == '"') {
                i++; columna++;
                salida.push_back({"TEXTO", texto, lineaInicio, columnaInicio});
            } else salida.push_back({"ERROR", "cadena de texto sin cerrar", lineaInicio, columnaInicio});
            continue;
        }

        if (i + 1 < n) {
            string dos = src.substr(i, 2);
            if (dos == ">=" || dos == "<=" || dos == "!=" || dos == "==") {
                salida.push_back({"COMP", dos, lineaInicio, columnaInicio});
                i += 2; columna += 2; continue;
            }
            if (dos == "&&" || dos == "||") {
                salida.push_back({dos, dos, lineaInicio, columnaInicio});
                i += 2; columna += 2; continue;
            }
        }

        string simbolo(1, c);
        if (c == '>' || c == '<') salida.push_back({"COMP", simbolo, lineaInicio, columnaInicio});
        else if (string("=!+-*/%(){}[],;").find(c) != string::npos)
            salida.push_back({simbolo, simbolo, lineaInicio, columnaInicio});
        else salida.push_back({"ERROR", "caracter no reconocido '" + simbolo + "'", lineaInicio, columnaInicio});
        i++; columna++;
    }
    salida.push_back({"EOF", "", linea, columna});
    return salida;
}

// Flujo de tokens compartido por el parser (y usado para ubicar los nodos del AST).
vector<Token> tokens;
int pos = 0;

// ============================================================
// ARBOL SINTACTICO ABSTRACTO (AST)
// Cada nodo guarda linea/columna para poder ubicar los errores semanticos.
// ============================================================
struct Nodo {
    string tipo;
    string valor;
    int linea;
    int columna;
    vector< shared_ptr<Nodo> > hijos;
    Nodo(const string& t, const string& v = "") : tipo(t), valor(v), linea(0), columna(0) {}
};

typedef shared_ptr<Nodo> NodoPtr;

// Crea un nodo ubicado en el token actual del parser.
NodoPtr crearNodo(const string& tipo, const string& valor = "") {
    NodoPtr n = make_shared<Nodo>(tipo, valor);
    if (!tokens.empty()) {
        int p = pos < (int)tokens.size() ? pos : (int)tokens.size() - 1;
        n->linea = tokens[p].linea;
        n->columna = tokens[p].columna;
    }
    return n;
}

// Crea un nodo ubicado en un token concreto (operador, palabra clave...).
NodoPtr nodoEn(const Token& t, const string& tipo, const string& valor = "") {
    NodoPtr n = make_shared<Nodo>(tipo, valor);
    n->linea = t.linea;
    n->columna = t.columna;
    return n;
}

void imprimirAST(const NodoPtr& nodo, int nivel = 0) {
    if (!nodo) return;
    for (int i = 0; i < nivel; i++) cout << "  ";
    cout << nodo->tipo;
    if (!nodo->valor.empty()) cout << ": " << nodo->valor;
    cout << endl;
    for (int i = 0; i < (int)nodo->hijos.size(); i++)
        imprimirAST(nodo->hijos[i], nivel + 1);
}

void guardarAST(ofstream& out, const NodoPtr& nodo, int nivel = 0) {
    if (!nodo) return;
    for (int i = 0; i < nivel; i++) out << "  ";
    out << nodo->tipo;
    if (!nodo->valor.empty()) out << ": " << nodo->valor;
    out << "\n";
    for (int i = 0; i < (int)nodo->hijos.size(); i++)
        guardarAST(out, nodo->hijos[i], nivel + 1);
}

// ============================================================
// ANALIZADOR SINTACTICO POR DESCENSO RECURSIVO
// Implementa la gramatica del documento Gramática_LP_LL1.
// ============================================================
struct ErrorSintactico { string mensaje; };
vector<string> erroresSintacticos;

const Token& actual() { return tokens[pos]; }

// Consulta de anticipacion: distingue void main de una funcion ordinaria.
// El parser sigue consumiendo exclusivamente los tokens del lexer.
const Token& siguiente() {
    return tokens[pos + 1 < (int)tokens.size() ? pos + 1 : pos];
}
bool es(const string& tipo) { return actual().tipo == tipo; }
void avanzar() { if (pos < (int)tokens.size() - 1) pos++; }

string describir(const Token& t) {
    if (t.tipo == "EOF") return "fin de archivo";
    if (t.tipo == "ID" || t.tipo == "NUM_INT" || t.tipo == "NUM_DEC" ||
        t.tipo == "TEXTO" || t.tipo == "COMP")
        return t.tipo + " ('" + t.lexema + "')";
    return "'" + t.lexema + "'";
}

void error(const string& esperado) {
    throw ErrorSintactico{"Error sintactico en linea " + to_string(actual().linea) +
        ", columna " + to_string(actual().columna) + ": se esperaba " + esperado +
        " pero se encontro " + describir(actual())};
}

// Para un delimitador que falta (; ) ]) el error se ubica justo despues del
// token anterior, que es donde el programador olvido escribirlo.
void errorTrasAnterior(const string& esperado) {
    const Token& p = tokens[pos - 1];
    int largo = (int)p.lexema.size() + (p.tipo == "TEXTO" ? 2 : 0);
    throw ErrorSintactico{"Error sintactico en linea " + to_string(p.linea) +
        ", columna " + to_string(p.columna + largo) + ": falta " + esperado};
}

void coincidir(const string& tipo, const string& nombre = "") {
    if (es(tipo)) { avanzar(); return; }
    string esperado = nombre.empty() ? "'" + tipo + "'" : nombre;
    if (pos > 0 && (tipo == ";" || tipo == ")" || tipo == "]")) errorTrasAnterior(esperado);
    error(esperado);
}

bool esTipoBase() {
    return es("char") || es("float") || es("int") || es("boolean");
}

bool esInicioExpresion() {
    return es("ID") || es("NUM_INT") || es("NUM_DEC") || es("TEXTO") ||
           es("+") || es("-") || es("!") || es("(");
}

// Declaraciones adelantadas
NodoPtr PROGRAMA();
NodoPtr LISTA_FUNCIONES();
NodoPtr DECLARACION_FUNCION();
NodoPtr TIPO();
NodoPtr TIPO_RETORNO();
NodoPtr DIMENSION();
NodoPtr PARAMETROS();
NodoPtr LISTA_PARAMETROS();
NodoPtr PRINCIPAL();
NodoPtr BLOQUE();
NodoPtr LISTA_VARIABLES();
NodoPtr LISTA_ID();
NodoPtr COMANDOS();
NodoPtr COMANDO();
NodoPtr LECTURA();
NodoPtr TERMINO_LECTURA();
NodoPtr NUEVO_TERMINO_LECTURA();
NodoPtr DIMENSION2();
NodoPtr ESCRITURA();
NodoPtr TERMINO_ESCRITURA();
NodoPtr NUEVO_TERMINO_ESCRITURA();
NodoPtr SELECCION();
NodoPtr SINO();
NodoPtr MIENTRAS();
NodoPtr ASIGNACION();
NodoPtr COMPLEMENTO();
NodoPtr FUNCION();
NodoPtr ARGUMENTOS();
NodoPtr NUEVO_ARGUMENTO();
NodoPtr RETORNO();
NodoPtr EXPRESION();
NodoPtr EXPRESION_O();
NodoPtr EXPRESION_Y();
NodoPtr EXPRESION_RELACIONAL();
NodoPtr EXPRESION_ADITIVA();
NodoPtr EXPRESION_MULTIPLICATIVA();
NodoPtr FACTOR();
NodoPtr TERMINO();
NodoPtr CONSTANTE();

// PROGRAMA -> LISTA_FUNCIONES PRINCIPAL EOF
NodoPtr PROGRAMA() {
    NodoPtr n = crearNodo("Programa");
    n->hijos.push_back(LISTA_FUNCIONES());
    n->hijos.push_back(PRINCIPAL());
    coincidir("EOF", "el fin del archivo despues del programa principal");
    return n;
}

// LISTA_FUNCIONES -> DECLARACION_FUNCION LISTA_FUNCIONES | epsilon
NodoPtr LISTA_FUNCIONES() {
    NodoPtr n = crearNodo("ListaFunciones");
    while ((esTipoBase() || es("void")) && !(es("void") && siguiente().tipo == "main"))
        n->hijos.push_back(DECLARACION_FUNCION());
    return n;
}

// DECLARACION_FUNCION -> TIPO_RETORNO ID ( PARAMETROS ) BLOQUE
NodoPtr DECLARACION_FUNCION() {
    NodoPtr n = crearNodo("DeclaracionFuncion");
    n->hijos.push_back(TIPO_RETORNO());
    if (!es("ID")) error("el identificador de la funcion");
    n->valor = actual().lexema;
    n->linea = actual().linea;        // la funcion se ubica en su nombre
    n->columna = actual().columna;
    avanzar();
    coincidir("(");
    n->hijos.push_back(PARAMETROS());
    coincidir(")");
    n->hijos.push_back(BLOQUE());
    return n;
}

// TIPO_RETORNO -> TIPO | void
NodoPtr TIPO_RETORNO() {
    if (es("void")) {
        NodoPtr n = crearNodo("TipoRetorno", "void");
        avanzar();
        return n;
    }
    NodoPtr n = crearNodo("TipoRetorno");
    n->hijos.push_back(TIPO());
    return n;
}

// TIPO -> TIPO_BASE DIMENSION
NodoPtr TIPO() {
    if (!esTipoBase()) error("un tipo base: char, float, int o boolean");
    NodoPtr n = crearNodo("Tipo", actual().lexema);
    avanzar();
    n->hijos.push_back(DIMENSION());
    return n;
}

// DIMENSION -> [ NUM_INT ] DIMENSION | epsilon
NodoPtr DIMENSION() {
    NodoPtr n = crearNodo("Dimension");
    while (es("[")) {
        avanzar();
        if (!es("NUM_INT")) error("un numero entero dentro de los corchetes");
        n->hijos.push_back(crearNodo("Tamanio", actual().lexema));
        avanzar();
        coincidir("]");
    }
    return n;
}

// PARAMETROS -> TIPO ID LISTA_PARAMETROS | epsilon
NodoPtr PARAMETROS() {
    NodoPtr n = crearNodo("Parametros");
    if (es(")")) return n;
    NodoPtr p = crearNodo("Parametro");
    p->hijos.push_back(TIPO());
    if (!es("ID")) error("el identificador del parametro");
    p->hijos.push_back(crearNodo("Identificador", actual().lexema));
    avanzar();
    n->hijos.push_back(p);
    n->hijos.push_back(LISTA_PARAMETROS());
    return n;
}

// LISTA_PARAMETROS -> , TIPO ID LISTA_PARAMETROS | epsilon
NodoPtr LISTA_PARAMETROS() {
    NodoPtr n = crearNodo("ListaParametros");
    while (es(",")) {
        avanzar();
        NodoPtr p = crearNodo("Parametro");
        p->hijos.push_back(TIPO());
        if (!es("ID")) error("el identificador del parametro");
        p->hijos.push_back(crearNodo("Identificador", actual().lexema));
        avanzar();
        n->hijos.push_back(p);
    }
    return n;
}

// PRINCIPAL -> [ void ] main ( ) BLOQUE
// Se admiten main() (regla descrita) y void main() (ejemplos del enunciado).
NodoPtr PRINCIPAL() {
    NodoPtr n = crearNodo("Principal");
    if (es("void")) {
        n->hijos.push_back(crearNodo("TipoRetorno", "void"));
        avanzar();
    }
    coincidir("main", "la palabra reservada main");
    coincidir("(");
    coincidir(")");
    n->hijos.push_back(BLOQUE());
    return n;
}

// BLOQUE -> { LISTA_VARIABLES COMANDOS }
NodoPtr BLOQUE() {
    coincidir("{");
    NodoPtr n = crearNodo("Bloque");
    n->hijos.push_back(LISTA_VARIABLES());
    n->hijos.push_back(COMANDOS());
    coincidir("}", "'}' para cerrar el bloque");
    return n;
}

// LISTA_VARIABLES -> TIPO ID LISTA_ID ; LISTA_VARIABLES | epsilon
NodoPtr LISTA_VARIABLES() {
    NodoPtr n = crearNodo("ListaVariables");
    while (esTipoBase()) {
        NodoPtr d = crearNodo("DeclaracionVariable");
        d->hijos.push_back(TIPO());
        if (!es("ID")) error("un identificador despues del tipo");
        d->hijos.push_back(crearNodo("Identificador", actual().lexema));
        avanzar();
        d->hijos.push_back(LISTA_ID());
        coincidir(";");
        n->hijos.push_back(d);
    }
    return n;
}

// LISTA_ID -> , ID LISTA_ID | epsilon
NodoPtr LISTA_ID() {
    NodoPtr n = crearNodo("ListaIdentificadores");
    while (es(",")) {
        avanzar();
        if (!es("ID")) error("un identificador despues de la coma");
        n->hijos.push_back(crearNodo("Identificador", actual().lexema));
        avanzar();
    }
    return n;
}

// COMANDOS -> COMANDO COMANDOS | epsilon
NodoPtr COMANDOS() {
    NodoPtr n = crearNodo("Comandos");
    while (!es("}") && !es("EOF")) {
        try {
            n->hijos.push_back(COMANDO());
        } catch (ErrorSintactico& e) {
            erroresSintacticos.push_back(e.mensaje);
            // Recuperacion sencilla hasta un separador o el cierre del bloque.
            while (!es(";") && !es("}") && !es("EOF")) avanzar();
            if (es(";")) avanzar();
        }
    }
    return n;
}

// COMANDO -> LECTURA | ESCRITURA | ASIGNACION | FUNCION | SELECCION | MIENTRAS | RETORNO
NodoPtr COMANDO() {
    if (es("scanf")) return LECTURA();
    if (es("println")) return ESCRITURA();
    if (es("ID")) return ASIGNACION();
    if (es("func")) {
        NodoPtr n = FUNCION();
        coincidir(";");
        return n;
    }
    if (es("if")) return SELECCION();
    if (es("while")) return MIENTRAS();
    if (es("return")) return RETORNO();
    error("scanf, println, una asignacion, func, if, while o return");
    return crearNodo("Error");
}

// LECTURA -> scanf ( TERMINO_LECTURA NUEVO_TERMINO_LECTURA ) ;
NodoPtr LECTURA() {
    Token kw = actual();
    coincidir("scanf");
    NodoPtr n = nodoEn(kw, "Lectura", "scanf");
    coincidir("(");
    n->hijos.push_back(TERMINO_LECTURA());
    n->hijos.push_back(NUEVO_TERMINO_LECTURA());
    coincidir(")");
    coincidir(";");
    return n;
}

// TERMINO_LECTURA -> ID DIMENSION2
NodoPtr TERMINO_LECTURA() {
    if (!es("ID")) error("un identificador en scanf");
    NodoPtr n = crearNodo("Identificador", actual().lexema);
    avanzar();
    n->hijos.push_back(DIMENSION2());
    return n;
}

// NUEVO_TERMINO_LECTURA -> , TERMINO_LECTURA NUEVO_TERMINO_LECTURA | epsilon
NodoPtr NUEVO_TERMINO_LECTURA() {
    NodoPtr n = crearNodo("MasTerminosLectura");
    while (es(",")) {
        avanzar();
        n->hijos.push_back(TERMINO_LECTURA());
    }
    return n;
}

// DIMENSION2 -> [ EXPRESION_ADITIVA ] DIMENSION2 | epsilon
NodoPtr DIMENSION2() {
    NodoPtr n = crearNodo("Indices");
    while (es("[")) {
        NodoPtr indice = crearNodo("Indice");
        avanzar();
        indice->hijos.push_back(EXPRESION_ADITIVA());
        coincidir("]");
        n->hijos.push_back(indice);
    }
    return n;
}

// ESCRITURA -> println ( TERMINO_ESCRITURA NUEVO_TERMINO_ESCRITURA ) ;
NodoPtr ESCRITURA() {
    Token kw = actual();
    coincidir("println");
    NodoPtr n = nodoEn(kw, "Escritura", "println");
    coincidir("(");
    n->hijos.push_back(TERMINO_ESCRITURA());
    n->hijos.push_back(NUEVO_TERMINO_ESCRITURA());
    coincidir(")");
    coincidir(";");
    return n;
}

// TERMINO_ESCRITURA -> ID DIMENSION2 | CONSTANTE | TEXTO
NodoPtr TERMINO_ESCRITURA() {
    if (es("ID")) {
        NodoPtr n = crearNodo("Identificador", actual().lexema);
        avanzar();
        n->hijos.push_back(DIMENSION2());
        return n;
    }
    if (es("NUM_INT") || es("NUM_DEC")) return CONSTANTE();
    if (es("TEXTO")) {
        NodoPtr n = crearNodo("Texto", actual().lexema);
        avanzar();
        return n;
    }
    error("un identificador, una constante o un texto en println");
    return crearNodo("Error");
}

// NUEVO_TERMINO_ESCRITURA -> , TERMINO_ESCRITURA NUEVO_TERMINO_ESCRITURA | epsilon
NodoPtr NUEVO_TERMINO_ESCRITURA() {
    NodoPtr n = crearNodo("MasTerminosEscritura");
    while (es(",")) {
        avanzar();
        n->hijos.push_back(TERMINO_ESCRITURA());
    }
    return n;
}

// SELECCION -> if ( EXPRESION ) BLOQUE SINO
NodoPtr SELECCION() {
    Token kw = actual();
    coincidir("if");
    NodoPtr n = nodoEn(kw, "Seleccion", "if");
    coincidir("(");
    n->hijos.push_back(EXPRESION());
    coincidir(")");
    n->hijos.push_back(BLOQUE());
    n->hijos.push_back(SINO());
    return n;
}

// SINO -> else BLOQUE | epsilon
NodoPtr SINO() {
    NodoPtr n = crearNodo("Sino");
    if (es("else")) {
        avanzar();
        n->hijos.push_back(BLOQUE());
    }
    return n;
}

// MIENTRAS -> while ( EXPRESION ) BLOQUE
NodoPtr MIENTRAS() {
    Token kw = actual();
    coincidir("while");
    NodoPtr n = nodoEn(kw, "Mientras", "while");
    coincidir("(");
    n->hijos.push_back(EXPRESION());
    coincidir(")");
    n->hijos.push_back(BLOQUE());
    return n;
}

// ASIGNACION -> ID = COMPLEMENTO ;
NodoPtr ASIGNACION() {
    if (!es("ID")) error("un identificador al inicio de la asignacion");
    NodoPtr n = crearNodo("Asignacion");
    n->hijos.push_back(crearNodo("Identificador", actual().lexema));
    avanzar();
    coincidir("=");
    n->hijos.push_back(COMPLEMENTO());
    coincidir(";");
    return n;
}

// COMPLEMENTO -> EXPRESION | FUNCION
NodoPtr COMPLEMENTO() {
    if (es("func")) return FUNCION();
    return EXPRESION();
}

// FUNCION -> func ID ( ARGUMENTOS )
NodoPtr FUNCION() {
    coincidir("func");
    if (!es("ID")) error("el nombre de la funcion despues de func");
    NodoPtr n = crearNodo("LlamadaFuncion", actual().lexema);
    avanzar();
    coincidir("(");
    n->hijos.push_back(ARGUMENTOS());
    coincidir(")");
    return n;
}

// ARGUMENTOS -> EXPRESION NUEVO_ARGUMENTO | epsilon
NodoPtr ARGUMENTOS() {
    NodoPtr n = crearNodo("Argumentos");
    if (es(")")) return n;
    n->hijos.push_back(EXPRESION());
    n->hijos.push_back(NUEVO_ARGUMENTO());
    return n;
}

// NUEVO_ARGUMENTO -> , EXPRESION NUEVO_ARGUMENTO | epsilon
NodoPtr NUEVO_ARGUMENTO() {
    NodoPtr n = crearNodo("MasArgumentos");
    while (es(",")) {
        avanzar();
        n->hijos.push_back(EXPRESION());
    }
    return n;
}

// RETORNO -> return EXPRESION ;
NodoPtr RETORNO() {
    Token kw = actual();
    coincidir("return");
    NodoPtr n = nodoEn(kw, "Retorno", "return");
    n->hijos.push_back(EXPRESION());
    coincidir(";");
    return n;
}

// EXPRESION -> EXPRESION_O
NodoPtr EXPRESION() { return EXPRESION_O(); }

// EXPRESION_O -> EXPRESION_Y ( || EXPRESION_Y )*
NodoPtr EXPRESION_O() {
    NodoPtr izq = EXPRESION_Y();
    while (es("||")) {
        Token tk = actual();
        avanzar();
        NodoPtr op = nodoEn(tk, "OperacionLogica", "||");
        op->hijos.push_back(izq);
        op->hijos.push_back(EXPRESION_Y());
        izq = op;
    }
    return izq;
}

// EXPRESION_Y -> EXPRESION_RELACIONAL ( && EXPRESION_RELACIONAL )*
NodoPtr EXPRESION_Y() {
    NodoPtr izq = EXPRESION_RELACIONAL();
    while (es("&&")) {
        Token tk = actual();
        avanzar();
        NodoPtr op = nodoEn(tk, "OperacionLogica", "&&");
        op->hijos.push_back(izq);
        op->hijos.push_back(EXPRESION_RELACIONAL());
        izq = op;
    }
    return izq;
}

// EXPRESION_RELACIONAL -> EXPRESION_ADITIVA ( comp EXPRESION_ADITIVA | epsilon )
NodoPtr EXPRESION_RELACIONAL() {
    NodoPtr izq = EXPRESION_ADITIVA();
    if (es("COMP")) {
        Token tk = actual();
        avanzar();
        NodoPtr op = nodoEn(tk, "OperacionRelacional", tk.lexema);
        op->hijos.push_back(izq);
        op->hijos.push_back(EXPRESION_ADITIVA());
        return op;
    }
    return izq;
}

// EXPRESION_ADITIVA -> EXPRESION_MULTIPLICATIVA ( (+ | -) EXPRESION_MULTIPLICATIVA )*
NodoPtr EXPRESION_ADITIVA() {
    NodoPtr izq = EXPRESION_MULTIPLICATIVA();
    while (es("+") || es("-")) {
        Token tk = actual();
        avanzar();
        NodoPtr op = nodoEn(tk, "OperacionAditiva", tk.lexema);
        op->hijos.push_back(izq);
        op->hijos.push_back(EXPRESION_MULTIPLICATIVA());
        izq = op;
    }
    return izq;
}

// EXPRESION_MULTIPLICATIVA -> FACTOR ( (* | / | %) FACTOR )*
// En el documento, la segunda linea de esta produccion aparece con el
// nombre repetido; se interpreta como EXPRESION_MULTIPLICATIVA2.
NodoPtr EXPRESION_MULTIPLICATIVA() {
    NodoPtr izq = FACTOR();
    while (es("*") || es("/") || es("%")) {
        Token tk = actual();
        avanzar();
        NodoPtr op = nodoEn(tk, "OperacionMultiplicativa", tk.lexema);
        op->hijos.push_back(izq);
        op->hijos.push_back(FACTOR());
        izq = op;
    }
    return izq;
}

// FACTOR -> SIGNO TERMINO | texto | ! FACTOR | ( EXPRESION )
NodoPtr FACTOR() {
    if (es("!")) {
        Token tk = actual();
        avanzar();
        NodoPtr n = nodoEn(tk, "Negacion", "!");
        n->hijos.push_back(FACTOR());
        return n;
    }
    if (es("TEXTO")) {
        NodoPtr n = crearNodo("Texto", actual().lexema);
        avanzar();
        return n;
    }
    if (es("(")) {
        Token tk = actual();
        avanzar();
        NodoPtr n = nodoEn(tk, "ExpresionAgrupada");
        n->hijos.push_back(EXPRESION());
        coincidir(")");
        return n;
    }
    string signo;
    Token tkSigno = actual();
    if (es("+") || es("-")) {
        signo = actual().lexema;
        avanzar();
    }
    NodoPtr termino = TERMINO();
    if (!signo.empty()) {
        NodoPtr n = nodoEn(tkSigno, "SignoUnario", signo);
        n->hijos.push_back(termino);
        return n;
    }
    return termino;
}

// TERMINO -> ID DIMENSION2 | CONSTANTE
NodoPtr TERMINO() {
    if (es("ID")) {
        NodoPtr n = crearNodo("Identificador", actual().lexema);
        avanzar();
        n->hijos.push_back(DIMENSION2());
        return n;
    }
    if (es("NUM_INT") || es("NUM_DEC")) return CONSTANTE();
    error("un identificador o una constante");
    return crearNodo("Error");
}

// CONSTANTE -> NUM_INT | NUM_DEC
NodoPtr CONSTANTE() {
    if (!es("NUM_INT") && !es("NUM_DEC")) error("una constante entera o decimal");
    NodoPtr n = crearNodo("Constante", actual().lexema);
    avanzar();
    return n;
}

// ============================================================
// ANALIZADOR SEMANTICO
// Recorre el AST, construye la tabla de simbolos (nombre, tipo, ancho,
// offset, contexto, categoria) y valida declaraciones, ambitos, tipos,
// condiciones, arreglos y funciones. No ejecuta ni genera codigo.
// ============================================================

// ---- Expresiones de tipo ------------------------------------------------
// base: char | float | int | boolean | texto | void | error
// dims: vacio = escalar; [2,3] = array(2, array(3, base))
struct TipoSem {
    string base;
    vector<int> dims;
    TipoSem(const string& b = "error") : base(b) {}
};

bool esErrorTipo(const TipoSem& t) { return t.base == "error"; }
bool esEscalar(const TipoSem& t) { return t.dims.empty(); }
bool esNumerico(const TipoSem& t) { return esEscalar(t) && (t.base == "int" || t.base == "float"); }
bool esBooleano(const TipoSem& t) { return esEscalar(t) && t.base == "boolean"; }
bool tiposIguales(const TipoSem& a, const TipoSem& b) { return a.base == b.base && a.dims == b.dims; }

// Unica conversion implicita (ensanchamiento): int -> float.
bool requiereConversion(const TipoSem& destino, const TipoSem& origen) {
    return esEscalar(destino) && esEscalar(origen) && destino.base == "float" && origen.base == "int";
}

// Compatibilidad para asignacion, paso de argumentos y return.
bool asignable(const TipoSem& destino, const TipoSem& origen) {
    if (esErrorTipo(destino) || esErrorTipo(origen)) return true; // evita errores en cascada
    return tiposIguales(destino, origen) || requiereConversion(destino, origen);
}

// Ejemplo: array(2, array(3, int))
string tipoATexto(const TipoSem& t) {
    string s = t.base;
    for (int i = (int)t.dims.size() - 1; i >= 0; i--)
        s = "array(" + to_string(t.dims[i]) + ", " + s + ")";
    return s;
}

// Anchos definidos por el esquema de referencia (TIPOBASE).
long long anchoBase(const string& b) {
    if (b == "char") return 1;
    if (b == "float") return 8;
    if (b == "int") return 4;
    if (b == "boolean") return 1;
    return 0;
}

// ---- Tabla de simbolos --------------------------------------------------
struct Simbolo {
    int id;                 // id asignado por el lexer a este nombre
    string nombre;
    TipoSem tipo;
    string tipoTexto;
    long long ancho;
    long long offset;
    string contexto;        // funcion a la que pertenece (o main / global)
    string categoria;       // variable | parametro | funcion
    int nivel;              // 0 = cuerpo de la funcion, >0 = bloques anidados
    int linea;
};

struct Firma {
    TipoSem retorno;
    vector<TipoSem> tipos;
    vector<string> nombres;
    int linea;
};

struct ErrorSem { int linea; int columna; string categoria; string mensaje; };
struct AvisoSem { int linea; string mensaje; };

vector<Simbolo> tablaSemantica;
vector< map<string, int> > ambitos;   // pila de ambitos: nombre -> indice en tablaSemantica
map<string, Firma> funciones;
vector<ErrorSem> erroresSemanticos;
vector<AvisoSem> avisosSemanticos;

// Estado del recorrido
string contextoActual;
long long offsetActual = 0;
int nivelActual = 0;
TipoSem retornoActual("void");
bool enMain = false;
bool huboReturn = false;

void errorSem(const NodoPtr& n, const string& categoria, const string& mensaje) {
    erroresSemanticos.push_back({n->linea, n->columna, categoria, mensaje});
}

void avisoSem(const NodoPtr& n, const string& mensaje) {
    avisosSemanticos.push_back({n->linea, mensaje});
}

void abrirAmbito() { ambitos.push_back(map<string, int>()); nivelActual++; }
void cerrarAmbito() { ambitos.pop_back(); nivelActual--; }

// addTS(nombre, tipo, ancho, offset, contexto): devuelve el indice o -1 si el
// nombre ya existe en el ambito actual.
int addTS(const string& nombre, const TipoSem& tipo, long long ancho, long long offset,
          const string& contexto, const string& categoria, int linea) {
    if (ambitos.back().count(nombre)) return -1;
    Simbolo s;
    s.id = buscarOAgregarSimbolo(nombre);
    s.nombre = nombre;
    s.tipo = tipo;
    s.tipoTexto = tipoATexto(tipo);
    s.ancho = ancho;
    s.offset = offset;
    s.contexto = contexto;
    s.categoria = categoria;
    s.nivel = nivelActual;
    s.linea = linea;
    tablaSemantica.push_back(s);
    int idx = (int)tablaSemantica.size() - 1;
    ambitos.back()[nombre] = idx;
    return idx;
}

// Busca desde el ambito mas interno hacia el mas externo.
int buscarTS(const string& nombre) {
    for (int i = (int)ambitos.size() - 1; i >= 0; i--) {
        map<string, int>::iterator it = ambitos[i].find(nombre);
        if (it != ambitos[i].end()) return it->second;
    }
    return -1;
}

// ---- Atributos type / width de TIPO y DIMENSION ---------------------------
//   DIMENSION -> [ num_int ] DIMENSION1
//       type  = array(num_int.lexval, DIMENSION1.type)
//       width = num_int.lexval x DIMENSION1.width
//   DIMENSION -> epsilon
//       type = TIPOBASE.type ; width = TIPOBASE.width
struct AtribTipo { TipoSem tipo; long long width; };

long long valorEntero(const string& lexema) {
    long long v = 0;
    for (size_t i = 0; i < lexema.size(); i++) {
        v = v * 10 + (lexema[i] - '0');
        if (v > 1000000000LL) return 1000000000LL; // tope para evitar desbordes
    }
    return v;
}

AtribTipo calcularDimension(const NodoPtr& dim, size_t i, const string& base) {
    if (!dim || i >= dim->hijos.size()) {
        AtribTipo r;
        r.tipo = TipoSem(base);
        r.width = anchoBase(base);
        return r;
    }
    long long num = valorEntero(dim->hijos[i]->valor);
    AtribTipo r = calcularDimension(dim, i + 1, base);       // DIMENSION1
    r.tipo.dims.insert(r.tipo.dims.begin(), (int)num);        // array(num, DIMENSION1.type)
    r.width = num * r.width;                                  // num x DIMENSION1.width
    if (r.width > 4000000000LL) r.width = 4000000000LL;
    return r;
}

// TIPO -> TIPOBASE DIMENSION : TIPO.type = DIMENSION.type ; TIPO.width = DIMENSION.width
AtribTipo calcularTipo(const NodoPtr& tipoNodo, bool reportar) {
    NodoPtr dim = tipoNodo->hijos.empty() ? NodoPtr() : tipoNodo->hijos[0];
    if (reportar && dim) {
        for (size_t i = 0; i < dim->hijos.size(); i++) {
            if (valorEntero(dim->hijos[i]->valor) <= 0)
                errorSem(dim->hijos[i], "declaracion",
                    "El tamano de un arreglo debe ser un entero mayor que cero (se encontro " +
                    dim->hijos[i]->valor + ").");
        }
    }
    AtribTipo r = calcularDimension(dim, 0, tipoNodo->valor);
    if (reportar && r.width > 2147483647LL)
        errorSem(tipoNodo, "declaracion", "El tamano total del tipo excede el maximo permitido.");
    return r;
}

// ---- Expresiones ----------------------------------------------------------
TipoSem analizarExpresion(const NodoPtr& n);
TipoSem analizarLlamada(const NodoPtr& n, bool comoValor);
void analizarBloque(const NodoPtr& bloque, bool nuevoAmbito);

// Identificador con indices opcionales: valida declaracion, indices enteros
// y cantidad de dimensiones. Devuelve el tipo resultante.
TipoSem analizarReferencia(const NodoPtr& n) {
    vector<NodoPtr> indices;
    if (!n->hijos.empty() && n->hijos[0]->tipo == "Indices")
        for (size_t i = 0; i < n->hijos[0]->hijos.size(); i++)
            indices.push_back(n->hijos[0]->hijos[i]->hijos[0]);

    vector<TipoSem> tiposIndice;
    for (size_t i = 0; i < indices.size(); i++) {
        TipoSem ti = analizarExpresion(indices[i]);
        if (!esErrorTipo(ti) && !(esEscalar(ti) && ti.base == "int")) {
            errorSem(indices[i], "tipos",
                "El indice del arreglo '" + n->valor + "' debe ser entero (int) pero es de tipo " +
                tipoATexto(ti) + ".");
            ti = TipoSem("error");
        }
        tiposIndice.push_back(ti);
    }

    int idx = buscarTS(n->valor);
    if (idx < 0) {
        errorSem(n, "declaracion", "La variable '" + n->valor + "' no ha sido declarada.");
        return TipoSem("error");
    }
    TipoSem t = tablaSemantica[idx].tipo;
    if (indices.size() > t.dims.size()) {
        errorSem(n, "tipos", "La variable '" + n->valor + "' tiene " + to_string(t.dims.size()) +
            " dimension(es) y se indexa con " + to_string(indices.size()) + ".");
        return TipoSem("error");
    }
    // Indice constante fuera de rango
    for (size_t i = 0; i < indices.size(); i++) {
        if (indices[i]->tipo == "Constante" && indices[i]->valor.find('.') == string::npos &&
            valorEntero(indices[i]->valor) >= t.dims[i])
            errorSem(indices[i], "tipos", "El indice " + indices[i]->valor + " esta fuera del rango de '" +
                n->valor + "' (tamano " + to_string(t.dims[i]) + ", indices validos 0.." +
                to_string(t.dims[i] - 1) + ").");
    }
    t.dims.erase(t.dims.begin(), t.dims.begin() + indices.size());
    return t;
}

TipoSem analizarAritmetica(const NodoPtr& n) {
    TipoSem a = analizarExpresion(n->hijos[0]);
    TipoSem b = analizarExpresion(n->hijos[1]);
    if (esErrorTipo(a) || esErrorTipo(b)) return TipoSem("error");
    const string& op = n->valor;
    if (!esNumerico(a) || !esNumerico(b)) {
        errorSem(n, "tipos", "La operacion aritmetica '" + op + "' requiere operandos numericos (int o float) pero se encontro " +
            tipoATexto(a) + " y " + tipoATexto(b) + ".");
        return TipoSem("error");
    }
    if (op == "%" && (a.base != "int" || b.base != "int")) {
        errorSem(n, "tipos", "El operador '%' requiere operandos int pero se encontro " +
            tipoATexto(a) + " y " + tipoATexto(b) + ".");
        return TipoSem("error");
    }
    if (a.base != b.base)
        avisoSem(n, "Conversion implicita int -> float en la operacion '" + op + "'.");
    return TipoSem((a.base == "float" || b.base == "float") ? "float" : "int");
}

TipoSem analizarRelacional(const NodoPtr& n) {
    TipoSem a = analizarExpresion(n->hijos[0]);
    TipoSem b = analizarExpresion(n->hijos[1]);
    if (esErrorTipo(a) || esErrorTipo(b)) return TipoSem("error");
    const string& op = n->valor;
    bool igualdad = (op == "==" || op == "!=");
    bool ok = (esNumerico(a) && esNumerico(b));
    if (!ok && esEscalar(a) && esEscalar(b) && a.base == b.base) {
        if (a.base == "char") ok = true;
        if (a.base == "boolean" && igualdad) ok = true;
    }
    if (!ok) {
        errorSem(n, "tipos", "La comparacion '" + op + "' requiere tipos compatibles pero se encontro " +
            tipoATexto(a) + " y " + tipoATexto(b) + ".");
        return TipoSem("error");
    }
    if (a.base != b.base && esNumerico(a))
        avisoSem(n, "Conversion implicita int -> float en la comparacion '" + op + "'.");
    return TipoSem("boolean");
}

TipoSem analizarLogica(const NodoPtr& n) {
    TipoSem a = analizarExpresion(n->hijos[0]);
    TipoSem b = analizarExpresion(n->hijos[1]);
    if (esErrorTipo(a) || esErrorTipo(b)) return TipoSem("error");
    if (!esBooleano(a) || !esBooleano(b)) {
        errorSem(n, "tipos", "La operacion logica '" + n->valor + "' requiere operandos boolean pero se encontro " +
            tipoATexto(a) + " y " + tipoATexto(b) + ".");
        return TipoSem("error");
    }
    return TipoSem("boolean");
}

TipoSem analizarExpresion(const NodoPtr& n) {
    if (!n) return TipoSem("error");
    const string& t = n->tipo;
    if (t == "Constante")
        return TipoSem(n->valor.find('.') != string::npos ? "float" : "int");
    if (t == "Texto") return TipoSem("texto");
    if (t == "Identificador") return analizarReferencia(n);
    if (t == "ExpresionAgrupada") return analizarExpresion(n->hijos[0]);
    if (t == "SignoUnario") {
        TipoSem a = analizarExpresion(n->hijos[0]);
        if (esErrorTipo(a)) return a;
        if (!esNumerico(a)) {
            errorSem(n, "tipos", "El signo unario '" + n->valor + "' requiere un operando numerico (int o float) pero se encontro " +
                tipoATexto(a) + ".");
            return TipoSem("error");
        }
        return a;
    }
    if (t == "Negacion") {
        TipoSem a = analizarExpresion(n->hijos[0]);
        if (esErrorTipo(a)) return a;
        if (!esBooleano(a)) {
            errorSem(n, "tipos", "El operador '!' requiere un operando boolean pero se encontro " +
                tipoATexto(a) + ".");
            return TipoSem("error");
        }
        return TipoSem("boolean");
    }
    if (t == "OperacionAditiva" || t == "OperacionMultiplicativa") return analizarAritmetica(n);
    if (t == "OperacionRelacional") return analizarRelacional(n);
    if (t == "OperacionLogica") return analizarLogica(n);
    if (t == "LlamadaFuncion") return analizarLlamada(n, true);
    return TipoSem("error");
}

// ---- Funciones ------------------------------------------------------------
// Devuelve los nodos Parametro de un nodo Parametros (primer parametro + lista).
vector<NodoPtr> listarParametros(const NodoPtr& params) {
    vector<NodoPtr> r;
    if (params->hijos.empty()) return r;
    r.push_back(params->hijos[0]);
    for (size_t i = 0; i < params->hijos[1]->hijos.size(); i++)
        r.push_back(params->hijos[1]->hijos[i]);
    return r;
}

TipoSem analizarLlamada(const NodoPtr& n, bool comoValor) {
    vector<NodoPtr> args;
    NodoPtr argumentos = n->hijos[0];
    if (!argumentos->hijos.empty()) {
        args.push_back(argumentos->hijos[0]);
        for (size_t i = 0; i < argumentos->hijos[1]->hijos.size(); i++)
            args.push_back(argumentos->hijos[1]->hijos[i]);
    }
    vector<TipoSem> tiposArgs;
    for (size_t i = 0; i < args.size(); i++) tiposArgs.push_back(analizarExpresion(args[i]));

    map<string, Firma>::iterator it = funciones.find(n->valor);
    if (it == funciones.end()) {
        errorSem(n, "funciones", "La funcion '" + n->valor + "' no ha sido declarada.");
        return TipoSem("error");
    }
    const Firma& f = it->second;
    if (args.size() != f.tipos.size()) {
        errorSem(n, "funciones", "La funcion '" + n->valor + "' espera " + to_string(f.tipos.size()) +
            " argumento(s) pero se recibieron " + to_string(args.size()) + ".");
    } else {
        for (size_t i = 0; i < args.size(); i++) {
            if (!asignable(f.tipos[i], tiposArgs[i])) {
                errorSem(args[i], "funciones", "El argumento " + to_string(i + 1) + " de la llamada a '" +
                    n->valor + "' es de tipo " + tipoATexto(tiposArgs[i]) + " pero el parametro '" +
                    f.nombres[i] + "' espera " + tipoATexto(f.tipos[i]) + ".");
            } else if (!esErrorTipo(tiposArgs[i]) && requiereConversion(f.tipos[i], tiposArgs[i])) {
                avisoSem(args[i], "Conversion implicita int -> float en el argumento " + to_string(i + 1) +
                    " de '" + n->valor + "'.");
            }
        }
    }
    if (comoValor && f.retorno.base == "void") {
        errorSem(n, "funciones", "La funcion '" + n->valor + "' es void y no devuelve ningun valor.");
        return TipoSem("error");
    }
    return f.retorno;
}

// Registra nombre, tipo de retorno y parametros de cada funcion antes de
// analizar los cuerpos (permite recursividad y llamadas a funciones posteriores).
void registrarFunciones(const NodoPtr& lista) {
    for (size_t k = 0; k < lista->hijos.size(); k++) {
        NodoPtr f = lista->hijos[k];
        Firma firma;
        firma.linea = f->linea;
        NodoPtr tr = f->hijos[0];
        if (tr->valor == "void") firma.retorno = TipoSem("void");
        else firma.retorno = calcularTipo(tr->hijos[0], true).tipo;

        vector<NodoPtr> params = listarParametros(f->hijos[1]);
        for (size_t i = 0; i < params.size(); i++) {
            firma.tipos.push_back(calcularTipo(params[i]->hijos[0], true).tipo);
            firma.nombres.push_back(params[i]->hijos[1]->valor);
        }

        if (funciones.count(f->valor)) {
            errorSem(f, "declaracion", "La funcion '" + f->valor + "' ya fue declarada (linea " +
                to_string(funciones[f->valor].linea) + ").");
            continue;
        }
        funciones[f->valor] = firma;

        string sig = "func(";
        for (size_t i = 0; i < firma.tipos.size(); i++) {
            if (i) sig += ", ";
            sig += tipoATexto(firma.tipos[i]);
        }
        sig += ") -> " + tipoATexto(firma.retorno);
        Simbolo s;
        s.id = buscarOAgregarSimbolo(f->valor);
        s.nombre = f->valor;
        s.tipo = firma.retorno;
        s.tipoTexto = sig;
        s.ancho = 0;
        s.offset = 0;
        s.contexto = "global";
        s.categoria = "funcion";
        s.nivel = 0;
        s.linea = f->linea;
        tablaSemantica.push_back(s);
    }
}

// ---- Declaraciones, comandos y bloques -------------------------------------
// D -> T id ; { top.put(id.lexeme, T.type, T.width, offset); offset = offset + T.width; }
void declararVariable(const NodoPtr& idNodo, const AtribTipo& at, const string& categoria) {
    int r = addTS(idNodo->valor, at.tipo, at.width, offsetActual, contextoActual, categoria, idNodo->linea);
    if (r < 0) {
        int previo = ambitos.back()[idNodo->valor];
        errorSem(idNodo, "declaracion", string(categoria == "parametro" ? "El parametro" : "La variable") +
            " '" + idNodo->valor + "' ya fue declarad" + (categoria == "parametro" ? "o" : "a") +
            " en este ambito (linea " + to_string(tablaSemantica[previo].linea) + ").");
    } else {
        offsetActual += at.width;
    }
}

void verificarCondicion(const NodoPtr& comando, const NodoPtr& expr, const string& palabra) {
    TipoSem t = analizarExpresion(expr);
    if (!esErrorTipo(t) && !esBooleano(t))
        errorSem(comando, "tipos", "La condicion del " + palabra + " debe ser de tipo boolean pero es de tipo " +
            tipoATexto(t) + ".");
}

void analizarComando(const NodoPtr& c) {
    const string& t = c->tipo;
    if (t == "Lectura") {
        vector<NodoPtr> terminos;
        terminos.push_back(c->hijos[0]);
        for (size_t i = 0; i < c->hijos[1]->hijos.size(); i++) terminos.push_back(c->hijos[1]->hijos[i]);
        for (size_t i = 0; i < terminos.size(); i++) {
            TipoSem ty = analizarReferencia(terminos[i]);
            if (!esErrorTipo(ty) && !esEscalar(ty))
                errorSem(terminos[i], "tipos", "scanf no puede leer el arreglo completo '" + terminos[i]->valor +
                    "'; indique un elemento con sus indices.");
        }
    } else if (t == "Escritura") {
        vector<NodoPtr> terminos;
        terminos.push_back(c->hijos[0]);
        for (size_t i = 0; i < c->hijos[1]->hijos.size(); i++) terminos.push_back(c->hijos[1]->hijos[i]);
        for (size_t i = 0; i < terminos.size(); i++) {
            if (terminos[i]->tipo != "Identificador") continue;
            TipoSem ty = analizarReferencia(terminos[i]);
            if (!esErrorTipo(ty) && !esEscalar(ty))
                errorSem(terminos[i], "tipos", "println no puede imprimir el arreglo completo '" + terminos[i]->valor +
                    "'; indique un elemento con sus indices.");
        }
    } else if (t == "Seleccion") {
        verificarCondicion(c, c->hijos[0], "if");
        analizarBloque(c->hijos[1], true);
        if (!c->hijos[2]->hijos.empty()) analizarBloque(c->hijos[2]->hijos[0], true);
    } else if (t == "Mientras") {
        verificarCondicion(c, c->hijos[0], "while");
        analizarBloque(c->hijos[1], true);
    } else if (t == "Asignacion") {
        NodoPtr lhs = c->hijos[0];
        NodoPtr rhs = c->hijos[1];
        TipoSem tl = analizarReferencia(lhs);
        TipoSem tr = (rhs->tipo == "LlamadaFuncion") ? analizarLlamada(rhs, true) : analizarExpresion(rhs);
        if (!esErrorTipo(tl) && !esErrorTipo(tr)) {
            if (!asignable(tl, tr))
                errorSem(c, "tipos", "No se puede asignar un valor de tipo " + tipoATexto(tr) +
                    " a la variable '" + lhs->valor + "' de tipo " + tipoATexto(tl) + ".");
            else if (requiereConversion(tl, tr))
                avisoSem(c, "Conversion implicita int -> float en la asignacion a '" + lhs->valor + "'.");
        }
    } else if (t == "LlamadaFuncion") {
        analizarLlamada(c, false);
    } else if (t == "Retorno") {
        TipoSem tr = analizarExpresion(c->hijos[0]);
        huboReturn = true;
        if (enMain) {
            errorSem(c, "funciones", "El programa principal (main) no puede retornar un valor.");
        } else if (retornoActual.base == "void") {
            errorSem(c, "funciones", "La funcion '" + contextoActual + "' es void y no puede retornar un valor.");
        } else if (!esErrorTipo(tr)) {
            if (!asignable(retornoActual, tr))
                errorSem(c, "funciones", "El valor retornado es de tipo " + tipoATexto(tr) +
                    " pero la funcion '" + contextoActual + "' retorna " + tipoATexto(retornoActual) + ".");
            else if (requiereConversion(retornoActual, tr))
                avisoSem(c, "Conversion implicita int -> float en el return de '" + contextoActual + "'.");
        }
    }
}

// BLOQUE -> { LISTA_VARIABLES COMANDOS }
void analizarBloque(const NodoPtr& bloque, bool nuevoAmbito) {
    if (nuevoAmbito) abrirAmbito();
    NodoPtr vars = bloque->hijos[0];
    NodoPtr cmds = bloque->hijos[1];
    for (size_t i = 0; i < vars->hijos.size(); i++) {
        NodoPtr d = vars->hijos[i];
        AtribTipo at = calcularTipo(d->hijos[0], true);
        declararVariable(d->hijos[1], at, "variable");
        for (size_t j = 0; j < d->hijos[2]->hijos.size(); j++)
            declararVariable(d->hijos[2]->hijos[j], at, "variable");
    }
    for (size_t i = 0; i < cmds->hijos.size(); i++) analizarComando(cmds->hijos[i]);
    if (nuevoAmbito) cerrarAmbito();
}

// DECFUNCION -> TIPORETORNO id ( PARAMETROS ) BLOQUE
//   context = id.lexval ; offset = 0 ; por cada parametro: addTS(...) ; offset += ancho
void analizarFuncion(const NodoPtr& f) {
    contextoActual = f->valor;
    offsetActual = 0;
    nivelActual = -1;
    enMain = false;
    huboReturn = false;
    NodoPtr tr = f->hijos[0];
    retornoActual = (tr->valor == "void") ? TipoSem("void") : calcularTipo(tr->hijos[0], false).tipo;

    abrirAmbito();   // ambito compartido por parametros y cuerpo de la funcion
    vector<NodoPtr> params = listarParametros(f->hijos[1]);
    for (size_t i = 0; i < params.size(); i++)
        declararVariable(params[i]->hijos[1], calcularTipo(params[i]->hijos[0], false), "parametro");
    analizarBloque(f->hijos[2], false);
    cerrarAmbito();

    if (retornoActual.base != "void" && !huboReturn)
        avisoSem(f, "La funcion '" + f->valor + "' no contiene ninguna instruccion return.");
}

void analizarPrincipal(const NodoPtr& p) {
    contextoActual = "main";
    offsetActual = 0;
    nivelActual = -1;
    enMain = true;
    huboReturn = false;
    retornoActual = TipoSem("void");
    abrirAmbito();
    analizarBloque(p->hijos.back(), false);
    cerrarAmbito();
}

bool ordenErrores(const ErrorSem& a, const ErrorSem& b) {
    if (a.linea != b.linea) return a.linea < b.linea;
    return a.columna < b.columna;
}

void analizarSemantica(const NodoPtr& raiz) {
    tablaSemantica.clear();
    ambitos.clear();
    funciones.clear();
    erroresSemanticos.clear();
    avisosSemanticos.clear();

    registrarFunciones(raiz->hijos[0]);
    for (size_t i = 0; i < raiz->hijos[0]->hijos.size(); i++)
        analizarFuncion(raiz->hijos[0]->hijos[i]);
    analizarPrincipal(raiz->hijos[1]);

    stable_sort(erroresSemanticos.begin(), erroresSemanticos.end(), ordenErrores);
}

string formatearErrorSem(const ErrorSem& e) {
    return "Error semantico en linea " + to_string(e.linea) + ", columna " + to_string(e.columna) +
           " [" + e.categoria + "]: " + e.mensaje;
}

// ============================================================
// ARCHIVOS DE SALIDA
// ============================================================
void guardarTokens() {
    ofstream out("tokens.txt");
    out << "LINEA\tCOLUMNA\tTIPO\tLEXEMA\n";
    for (int i = 0; i < (int)tokens.size(); i++)
        out << tokens[i].linea << "\t" << tokens[i].columna << "\t"
            << tokens[i].tipo << "\t" << tokens[i].lexema << "\n";
}

// Tabla de simbolos del lexer (solo ID y nombre). Se sobrescribe con la
// version completa si el programa llega al analisis semantico.
void guardarTablaSimbolos() {
    ofstream out("tabla_simbolos.txt");
    out << "ID\tNOMBRE\n";
    for (int i = 0; i < (int)nombresSimbolos.size(); i++)
        out << idsSimbolos[i] << "\t" << nombresSimbolos[i] << "\n";
}

void escribirTablaSemantica(ostream& out) {
    out << "ID\tNOMBRE\tTIPO\tANCHO\tOFFSET\tCONTEXTO\tCATEGORIA\tNIVEL\n";
    for (size_t i = 0; i < tablaSemantica.size(); i++) {
        const Simbolo& s = tablaSemantica[i];
        out << s.id << "\t" << s.nombre << "\t" << s.tipoTexto << "\t";
        if (s.categoria == "funcion") out << "-\t-\t";
        else out << s.ancho << "\t" << s.offset << "\t";
        out << s.contexto << "\t" << s.categoria << "\t" << s.nivel << "\n";
    }
}

void guardarTablaSimbolosSemantica() {
    ofstream out("tabla_simbolos.txt");
    escribirTablaSemantica(out);
}

void guardarErrores(const vector<string>& errores) {
    ofstream out("errores.txt");
    if (errores.empty()) out << "Sin errores.\n";
    else for (int i = 0; i < (int)errores.size(); i++) out << errores[i] << "\n";
}

// ============================================================
// PROGRAMA PRINCIPAL
// ============================================================
int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "Uso: " << argv[0] << " archivo.lp" << endl;
        return 1;
    }

    ifstream f(argv[1]);
    if (!f) {
        cout << "No se pudo abrir " << argv[1] << endl;
        return 1;
    }

    string codigo, linea;
    while (getline(f, linea)) codigo += linea + "\n";
    f.close();

    // Vaciar el AST anterior evita confundir una ejecucion rechazada con
    // el arbol de un programa aceptado previamente.
    ofstream limpiarAST("ast.txt", ios::trunc);
    if (!limpiarAST) {
        cerr << "No se puede escribir ast.txt en la carpeta actual." << endl;
        return 2;
    }
    limpiarAST.close();

    vector<string> errores;
    tokens = analizarLexico(codigo);

    cout << "=== TOKENS ===\n";
    for (int i = 0; i < (int)tokens.size(); i++)
        cout << "Linea " << tokens[i].linea << ", columna " << tokens[i].columna
             << "\t" << tokens[i].tipo << "\t" << tokens[i].lexema << endl;

    cout << "=== TABLA DE SIMBOLOS (LEXICO) ===\n";
    for (int i = 0; i < (int)nombresSimbolos.size(); i++)
        cout << idsSimbolos[i] << "\t" << nombresSimbolos[i] << endl;
    guardarTokens();
    guardarTablaSimbolos();

    for (int i = 0; i < (int)tokens.size(); i++) {
        if (tokens[i].tipo == "ERROR") {
            errores.push_back("Error lexico en linea " + to_string(tokens[i].linea) +
                ", columna " + to_string(tokens[i].columna) + ": " + tokens[i].lexema);
        }
    }

    if (!errores.empty()) {
        for (int i = 0; i < (int)errores.size(); i++) cout << errores[i] << endl;
        guardarErrores(errores);
        cout << "Programa RECHAZADO por errores lexicos." << endl;
        return 1;
    }

    cout << "=== ANALISIS SINTACTICO ===\n";
    int codigoSalida = 0;
    bool semanticaEjecutada = false;
    try {
        pos = 0;
        erroresSintacticos.clear();
        NodoPtr raiz = PROGRAMA();

        if (!erroresSintacticos.empty()) {
            for (int i = 0; i < (int)erroresSintacticos.size(); i++) {
                errores.push_back(erroresSintacticos[i]);
                cout << erroresSintacticos[i] << endl;
            }
            cout << "Programa RECHAZADO por errores sintacticos." << endl;
            codigoSalida = 1;
        } else {
            cout << "Programa ACEPTADO: la estructura es sintacticamente correcta." << endl;

            // ---------------- ANALISIS SEMANTICO ----------------
            cout << "\n=== ANALISIS SEMANTICO ===\n\n";
            analizarSemantica(raiz);
            semanticaEjecutada = true;

            for (size_t i = 0; i < erroresSemanticos.size(); i++) {
                const ErrorSem& e = erroresSemanticos[i];
                cout << "Error semantico en linea " << e.linea << ", columna " << e.columna
                     << " [" << e.categoria << "]:" << endl;
                cout << e.mensaje << endl << endl;
                errores.push_back(formatearErrorSem(e));
            }
            if (!avisosSemanticos.empty()) {
                cout << "Avisos (no afectan la validez):" << endl;
                for (size_t i = 0; i < avisosSemanticos.size(); i++)
                    cout << "  Linea " << avisosSemanticos[i].linea << ": "
                         << avisosSemanticos[i].mensaje << endl;
                cout << endl;
            }

            if (erroresSemanticos.empty()) {
                cout << "Resultado: PROGRAMA SEMANTICAMENTE VALIDO" << endl;
            } else {
                cout << "Total de errores semanticos: " << erroresSemanticos.size() << endl;
                cout << "Resultado: PROGRAMA SEMANTICAMENTE INVALIDO" << endl;
                codigoSalida = 1;
            }

            cout << "\n=== TABLA DE SIMBOLOS (SEMANTICA) ===\n";
            escribirTablaSemantica(cout);
            guardarTablaSimbolosSemantica();

            // El AST solo se publica para programas aceptados por todas las fases.
            if (codigoSalida == 0) {
                cout << "\n=== AST (ARBOL SINTACTICO ABSTRACTO) ===\n";
                imprimirAST(raiz);
                ofstream ast("ast.txt");
                guardarAST(ast, raiz);
                ast.close();
                cout << "AST guardado en ast.txt" << endl;
            }
        }
    } catch (ErrorSintactico& e) {
        // Conservar tambien los errores recuperados antes del error fatal.
        for (const string& mensaje : erroresSintacticos) {
            errores.push_back(mensaje);
            cout << mensaje << endl;
        }
        errores.push_back(e.mensaje);
        cout << e.mensaje << endl;
        cout << "Programa RECHAZADO." << endl;
        codigoSalida = 1;
    }

    guardarErrores(errores);
    cout << "Archivos generados: tokens.txt, tabla_simbolos.txt, errores.txt";
    if (codigoSalida == 0 && semanticaEjecutada) cout << " y ast.txt";
    cout << endl;
    return codigoSalida;
}

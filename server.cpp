#define _WIN32_WINNT 0x0A00

#ifdef _WIN32
    #define CPPHTTPLIB_USE_POLL
    #include <winsock2.h>
    #include <ws2tcpip.h>
#endif

#include "httplib.h"
#include <iostream>
#include <string>
#include <sstream>
#include <vector>
#include <map>
#include <cctype>
#include <algorithm>
#include <regex>

// Estructura para almacenar los resultados del compilador
enum TipoToken {
    KEYWORD,           // int, float, string, if, while, for, let
    IDENTIFICADOR,
    NUMERO_ENTERO,
    NUMERO_DECIMAL,
    CADENA,            // "texto"
    CARACTER,          // 'a'
    OPERADOR_ARIT,     // +, -, *, /
    OPERADOR_REL,      // ==, !=, <, >, <=, >=
    IGUAL,             // =
    PUNTO_COMA,        // ;
    PARENTESIS_IZQ,    // (
    PARENTESIS_DER,    // )
    LLAVE_IZQ,         // {
    LLAVE_DER,         // }
    COMA,              // ,
    DESCONOCIDO,
    FIN
};

struct Token {
    TipoToken tipo;
    std::string valor;
    int linea;
    int columna;
};

struct Variable {
    std::string nombre;
    std::string tipo;
    bool inicializada;
    int lineaDeclaracion;
};

struct ResultadoCompilacion {
    std::string lexico;
    std::string sintactico;
    std::string semantico;
    std::string validaciones;
    bool exitoso;
    int errores;
    int advertencias;
};

// =====================================================
// 1. ANALIZADOR LÉXICO (TOKENIZADOR)

class AnalizadorLexico {
private:
    std::string codigo;
    size_t pos;
    int linea;
    int columna;
    std::vector<std::string> palabras_clave = {
        "int", "float", "string", "double", "short", "char", "let",
        "if", "else", "while", "for"
    };
    std::vector<std::string> errores;

    bool esPalabraClave(const std::string& palabra) {
        return std::find(palabras_clave.begin(), palabras_clave.end(), palabra) != palabras_clave.end();
    }

    void saltarEspacios() {
        while (pos < codigo.length() && isspace(codigo[pos])) {
            if (codigo[pos] == '\n') {
                linea++;
                columna = 1;
            } else {
                columna++;
            }
            pos++;
        }
    }

    void saltarComentarios() {
        // Comentarios de una línea //
        if (pos + 1 < codigo.length() && codigo[pos] == '/' && codigo[pos+1] == '/') {
            while (pos < codigo.length() && codigo[pos] != '\n') {
                pos++;
            }
        }
        // Comentarios multi-línea /* */
        if (pos + 1 < codigo.length() && codigo[pos] == '/' && codigo[pos+1] == '*') {
            pos += 2;
            while (pos + 1 < codigo.length() && !(codigo[pos] == '*' && codigo[pos+1] == '/')) {
                if (codigo[pos] == '\n') linea++;
                pos++;
            }
            pos += 2;
        }
    }

public:
    AnalizadorLexico(const std::string& cod) : codigo(cod), pos(0), linea(1), columna(1) {}

    std::vector<Token> tokenizar() {
        std::vector<Token> tokens;

        while (pos < codigo.length()) {
            saltarEspacios();
            saltarComentarios();
            if (pos >= codigo.length()) break;

            Token token;
            token.linea = linea;
            token.columna = columna;

            // Cadenas "..."
            if (codigo[pos] == '"') {
                pos++;
                columna++;
                std::string cadena;
                while (pos < codigo.length() && codigo[pos] != '"') {
                    cadena += codigo[pos++];
                    columna++;
                }
                if (pos < codigo.length()) {
                    pos++; // cerrar "
                    columna++;
                }
                token.tipo = CADENA;
                token.valor = cadena;
                tokens.push_back(token);
            }
            // Caracteres '...'
            else if (codigo[pos] == '\'') {
                pos++;
                columna++;
                std::string caracter;
                if (pos < codigo.length() && codigo[pos] != '\'') {
                    caracter += codigo[pos++];
                    columna++;
                }
                if (pos < codigo.length() && codigo[pos] == '\'') {
                    pos++;
                    columna++;
                }
                token.tipo = CARACTER;
                token.valor = caracter;
                tokens.push_back(token);
            }
            // Identificadores y palabras clave
            else if (isalpha(codigo[pos]) || codigo[pos] == '_') {
                std::string palabra;
                while (pos < codigo.length() && (isalnum(codigo[pos]) || codigo[pos] == '_')) {
                    palabra += codigo[pos++];
                    columna++;
                }
                
                if (esPalabraClave(palabra)) {
                    token.tipo = KEYWORD;
                } else {
                    token.tipo = IDENTIFICADOR;
                }
                token.valor = palabra;
                tokens.push_back(token);
            }
            // Números
            else if (isdigit(codigo[pos])) {
                std::string numero;
                bool esDecimal = false;
                while (pos < codigo.length() && (isdigit(codigo[pos]) || codigo[pos] == '.')) {
                    if (codigo[pos] == '.') {
                        if (esDecimal) break; // evitar múltiples puntos
                        esDecimal = true;
                    }
                    numero += codigo[pos++];
                    columna++;
                }
                token.tipo = esDecimal ? NUMERO_DECIMAL : NUMERO_ENTERO;
                token.valor = numero;
                tokens.push_back(token);
            }
            // Operadores y símbolos
            else {
                char c = codigo[pos++];
                columna++;
                
                // Operadores de dos caracteres
                if (pos < codigo.length()) {
                    std::string op2 = std::string(1, c) + codigo[pos];
                    if (op2 == "==" || op2 == "!=" || op2 == "<=" || op2 == ">=") {
                        token.tipo = OPERADOR_REL;
                        token.valor = op2;
                        pos++;
                        columna++;
                        tokens.push_back(token);
                        continue;
                    }
                }
                
                token.valor = std::string(1, c);
                
                switch (c) {
                    case '+': case '-': case '*': case '/': case '%':
                        token.tipo = OPERADOR_ARIT;
                        break;
                    case '<': case '>':
                        token.tipo = OPERADOR_REL;
                        break;
                    case '=':
                        token.tipo = IGUAL;
                        break;
                    case ';':
                        token.tipo = PUNTO_COMA;
                        break;
                    case '(':
                        token.tipo = PARENTESIS_IZQ;
                        break;
                    case ')':
                        token.tipo = PARENTESIS_DER;
                        break;
                    case '{':
                        token.tipo = LLAVE_IZQ;
                        break;
                    case '}':
                        token.tipo = LLAVE_DER;
                        break;
                    case ',':
                        token.tipo = COMA;
                        break;
                    default:
                        token.tipo = DESCONOCIDO;
                        errores.push_back("Línea " + std::to_string(linea) + 
                                        ": Carácter desconocido '" + std::string(1, c) + "'");
                }
                tokens.push_back(token);
            }
        }

        return tokens;
    }

    std::vector<std::string> getErrores() { return errores; }
};

// =====================================================
// 2. ANALIZADOR SINTÁCTICO (PARSER)

class AnalizadorSintactico {
private:
    std::vector<Token> tokens;
    size_t pos;
    std::ostringstream arbol;
    int nivel;
    std::vector<std::string> errores;

    void imprimir(const std::string& msg) {
        for (int i = 0; i < nivel; i++) arbol << "│  ";
        arbol << msg << "\n";
    }

    Token actual() {
        if (pos < tokens.size()) return tokens[pos];
        Token fin; fin.tipo = FIN;
        return fin;
    }

    Token siguiente() {
        if (pos + 1 < tokens.size()) return tokens[pos + 1];
        Token fin; fin.tipo = FIN;
        return fin;
    }

    void avanzar() { pos++; }

    bool esperar(TipoToken tipo, const std::string& esperado = "") {
        if (actual().tipo == tipo) {
            avanzar();
            return true;
        }
        errores.push_back("Error sintáctico línea " + std::to_string(actual().linea) + 
                         ": Se esperaba " + (esperado.empty() ? "otro token" : esperado));
        return false;
    }

    void declaracion() {
        imprimir("├─ Declaración");
        nivel++;
        
        std::string tipo = actual().valor;
        imprimir("│  ├─ Tipo: " + tipo);
        avanzar();
        
        if (actual().tipo == IDENTIFICADOR) {
            imprimir("│  ├─ Variable: " + actual().valor);
            avanzar();
            
            if (actual().tipo == IGUAL) {
                imprimir("│  ├─ Operador: =");
                avanzar();
                expresion();
            }
            
            if (actual().tipo == PUNTO_COMA) {
                imprimir("│  └─ ;");
                avanzar();
            } else {
                errores.push_back("Error línea " + std::to_string(actual().linea) + 
                                ": Se esperaba ';'");
            }
        }
        nivel--;
    }

    void asignacion() {
        imprimir("├─ Asignación");
        nivel++;
        
        imprimir("│  ├─ Variable: " + actual().valor);
        avanzar();
        
        if (esperar(IGUAL, "'='")) {
            imprimir("│  ├─ Operador: =");
            expresion();
        }
        
        if (actual().tipo == PUNTO_COMA) {
            imprimir("│  └─ ;");
            avanzar();
        }
        nivel--;
    }

    void expresion() {
        imprimir("│  └─ Expresión");
        nivel++;
        
        termino();
        
        while (actual().tipo == OPERADOR_ARIT) {
            imprimir("│     ├─ Operador: " + actual().valor);
            avanzar();
            termino();
        }
        nivel--;
    }

    void termino() {
        if (actual().tipo == IDENTIFICADOR) {
            imprimir("│     └─ ID: " + actual().valor);
            avanzar();
        } else if (actual().tipo == NUMERO_ENTERO || actual().tipo == NUMERO_DECIMAL) {
            imprimir("│     └─ Número: " + actual().valor);
            avanzar();
        } else if (actual().tipo == CADENA) {
            imprimir("│     └─ Cadena: \"" + actual().valor + "\"");
            avanzar();
        } else if (actual().tipo == CARACTER) {
            imprimir("│     └─ Carácter: '" + actual().valor + "'");
            avanzar();
        } else if (actual().tipo == PARENTESIS_IZQ) {
            avanzar();
            expresion();
            esperar(PARENTESIS_DER, "')'");
        }
    }

    void estructuraIf() {
        imprimir("├─ Estructura IF");
        nivel++;
        avanzar(); // consumir 'if'
        
        if (esperar(PARENTESIS_IZQ, "'('")) {
            imprimir("│  ├─ Condición");
            nivel++;
            condicion();
            nivel--;
            esperar(PARENTESIS_DER, "')'");
        }
        
        if (actual().tipo == LLAVE_IZQ) {
            imprimir("│  └─ Bloque");
            avanzar();
            nivel++;
            while (actual().tipo != LLAVE_DER && actual().tipo != FIN) {
                sentencia();
            }
            nivel--;
            esperar(LLAVE_DER, "'}'");
        }
        nivel--;
    }

    void estructuraWhile() {
        imprimir("├─ Estructura WHILE");
        nivel++;
        avanzar(); // consumir 'while'
        
        if (esperar(PARENTESIS_IZQ, "'('")) {
            imprimir("│  ├─ Condición");
            nivel++;
            condicion();
            nivel--;
            esperar(PARENTESIS_DER, "')'");
        }
        
        if (actual().tipo == LLAVE_IZQ) {
            imprimir("│  └─ Bloque");
            avanzar();
            nivel++;
            while (actual().tipo != LLAVE_DER && actual().tipo != FIN) {
                sentencia();
            }
            nivel--;
            esperar(LLAVE_DER, "'}'");
        }
        nivel--;
    }

    void estructuraFor() {
        imprimir("├─ Estructura FOR");
        nivel++;
        avanzar(); // consumir 'for'
        
        if (esperar(PARENTESIS_IZQ, "'('")) {
            imprimir("│  ├─ Inicialización");
            nivel++;
            if (actual().tipo == KEYWORD) {
                declaracion();
            } else {
                asignacion();
            }
            nivel--;
            
            imprimir("│  ├─ Condición");
            nivel++;
            condicion();
            esperar(PUNTO_COMA, "';'");
            nivel--;
            
            imprimir("│  ├─ Incremento");
            nivel++;
            if (actual().tipo == IDENTIFICADOR) {
                asignacion();
            }
            nivel--;
            
            esperar(PARENTESIS_DER, "')'");
        }
        
        if (actual().tipo == LLAVE_IZQ) {
            imprimir("│  └─ Bloque");
            avanzar();
            nivel++;
            while (actual().tipo != LLAVE_DER && actual().tipo != FIN) {
                sentencia();
            }
            nivel--;
            esperar(LLAVE_DER, "'}'");
        }
        nivel--;
    }

    void condicion() {
        expresion();
        if (actual().tipo == OPERADOR_REL) {
            imprimir("│     ├─ Operador: " + actual().valor);
            avanzar();
            expresion();
        }
    }

    void sentencia() {
        if (actual().tipo == KEYWORD) {
            std::string kw = actual().valor;
            if (kw == "if") {
                estructuraIf();
            } else if (kw == "while") {
                estructuraWhile();
            } else if (kw == "for") {
                estructuraFor();
            } else {
                declaracion();
            }
        } else if (actual().tipo == IDENTIFICADOR) {
            asignacion();
        } else {
            avanzar();
        }
    }

public:
    AnalizadorSintactico(const std::vector<Token>& toks) : tokens(toks), pos(0), nivel(0) {}

    std::string analizar() {
        arbol << "Programa\n";
        
        while (pos < tokens.size() && actual().tipo != FIN) {
            sentencia();
        }
        
        return arbol.str();
    }

    std::vector<std::string> getErrores() { return errores; }
};

// =====================================================
// 3. ANALIZADOR SEMÁNTICO

class AnalizadorSemantico {
private:
    std::vector<Token> tokens;
    std::map<std::string, Variable> tablaSimbolos;
    std::ostringstream resultado;
    std::vector<std::string> errores;
    std::vector<std::string> advertencias;
    size_t pos;

    Token actual() {
        if (pos < tokens.size()) return tokens[pos];
        Token fin; fin.tipo = FIN;
        return fin;
    }

    void avanzar() { pos++; }

    bool esCompatible(const std::string& tipo1, const std::string& tipo2) {
        if (tipo1 == tipo2) return true;
        // int, short, char son compatibles
        if ((tipo1 == "int" || tipo1 == "short" || tipo1 == "char") &&
            (tipo2 == "int" || tipo2 == "short" || tipo2 == "char")) return true;
        // float y double son compatibles
        if ((tipo1 == "float" || tipo1 == "double") &&
            (tipo2 == "float" || tipo2 == "double")) return true;
        return false;
    }

    std::string inferirTipo(const Token& token) {
        if (token.tipo == NUMERO_ENTERO) return "int";
        if (token.tipo == NUMERO_DECIMAL) return "float";
        if (token.tipo == CADENA) return "string";
        if (token.tipo == CARACTER) return "char";
        return "desconocido";
    }

public:
    AnalizadorSemantico(const std::vector<Token>& toks) : tokens(toks), pos(0) {}

    std::string analizar() {
        resultado << "=== ANÁLISIS SEMÁNTICO ===\n\n";
        
        while (pos < tokens.size()) {
            Token tok = actual();
            
            // Declaraciones
            if (tok.tipo == KEYWORD && 
                (tok.valor == "int" || tok.valor == "float" || tok.valor == "string" || 
                 tok.valor == "double" || tok.valor == "short" || tok.valor == "char" || 
                 tok.valor == "let")) {
                
                std::string tipo = tok.valor;
                avanzar();
                
                if (actual().tipo == IDENTIFICADOR) {
                    std::string nombre = actual().valor;
                    int linea = actual().linea;
                    
                    // Verificar redeclaración
                    if (tablaSimbolos.find(nombre) != tablaSimbolos.end()) {
                        errores.push_back("ERROR línea " + std::to_string(linea) + 
                                        ": Variable '" + nombre + "' ya declarada en línea " + 
                                        std::to_string(tablaSimbolos[nombre].lineaDeclaracion));
                    } else {
                        Variable var;
                        var.nombre = nombre;
                        var.tipo = tipo;
                        var.inicializada = false;
                        var.lineaDeclaracion = linea;
                        
                        avanzar();
                        
                        // Verificar inicialización
                        if (actual().tipo == IGUAL) {
                            avanzar();
                            Token valorToken = actual();
                            std::string tipoValor = inferirTipo(valorToken);
                            
                            // Inferencia de tipo para 'let'
                            if (tipo == "let") {
                                var.tipo = tipoValor;
                                tipo = tipoValor;
                            }
                            
                            // Verificar compatibilidad de tipos
                            if (!esCompatible(tipo, tipoValor) && tipoValor != "desconocido") {
                                errores.push_back("ERROR línea " + std::to_string(linea) + 
                                                ": Tipo incompatible. Variable '" + nombre + 
                                                "' es '" + tipo + "' pero se asigna '" + tipoValor + "'");
                            }
                            
                            var.inicializada = true;
                        } else {
                            advertencias.push_back("ADVERTENCIA línea " + std::to_string(linea) + 
                                                 ": Variable '" + nombre + "' declarada pero no inicializada");
                        }
                        
                        tablaSimbolos[nombre] = var;
                        resultado << "✓ Variable '" << nombre << "' tipo '" << var.tipo << "' declarada";
                        if (var.inicializada) resultado << " e inicializada";
                        resultado << "\n";
                    }
                }
            }
            // Asignaciones y uso de variables
            else if (tok.tipo == IDENTIFICADOR) {
                std::string nombre = tok.valor;
                int linea = tok.linea;
                
                // Verificar si la variable está declarada
                if (tablaSimbolos.find(nombre) == tablaSimbolos.end()) {
                    errores.push_back("ERROR línea " + std::to_string(linea) + 
                                    ": Variable '" + nombre + "' no declarada");
                } else {
                    // Marcar como usada
                    if (!tablaSimbolos[nombre].inicializada) {
                        advertencias.push_back("ADVERTENCIA línea " + std::to_string(linea) + 
                                             ": Variable '" + nombre + "' usada sin inicializar");
                    }
                    tablaSimbolos[nombre].inicializada = true;
                }
            }
            
            avanzar();
        }
        
        // Resumen
        resultado << "\n--- TABLA DE SÍMBOLOS ---\n";
        for (const auto& par : tablaSimbolos) {
            resultado << "• " << par.second.nombre << " : " << par.second.tipo;
            if (par.second.inicializada) {
                resultado << " ✓";
            } else {
                resultado << " ⚠";
            }
            resultado << "\n";
        }
        
        resultado << "\n--- RESUMEN ---\n";
        resultado << "Variables declaradas: " << tablaSimbolos.size() << "\n";
        resultado << "Errores semánticos: " << errores.size() << "\n";
        resultado << "Advertencias: " << advertencias.size() << "\n";
        
        if (!errores.empty()) {
            resultado << "\n--- ERRORES ---\n";
            for (const auto& err : errores) {
                resultado << "❌ " << err << "\n";
            }
        }
        
        if (!advertencias.empty()) {
            resultado << "\n--- ADVERTENCIAS ---\n";
            for (const auto& adv : advertencias) {
                resultado << "⚠️  " << adv << "\n";
            }
        }
        
        return resultado.str();
    }

    int getNumErrores() { return errores.size(); }
    int getNumAdvertencias() { return advertencias.size(); }
};

// =====================================================
// FUNCIÓN PRINCIPAL DE COMPILACIÓN

ResultadoCompilacion compilar(const std::string& codigo) {
    ResultadoCompilacion resultado;
    resultado.exitoso = true;
    resultado.errores = 0;
    resultado.advertencias = 0;
    
    if (codigo.empty() || codigo.find_first_not_of(" \t\n\r") == std::string::npos) {
        resultado.lexico = "⚠️ No hay código para analizar";
        resultado.sintactico = "⚠️ No hay código para analizar";
        resultado.semantico = "⚠️ No hay código para analizar";
        resultado.validaciones = "❌ ERROR: Código vacío o solo contiene espacios";
        resultado.exitoso = false;
        resultado.errores = 1;
        return resultado;
    }
    
    try {
        // 1. ANÁLISIS LÉXICO
        AnalizadorLexico lexico(codigo);
        std::vector<Token> tokens = lexico.tokenizar();
        
        std::ostringstream lex_out;
        lex_out << "=== ANÁLISIS LÉXICO ===\n\n";
        lex_out << "Tokens encontrados:\n";
        lex_out << "─────────────────────────────────────────\n";
        
        for (size_t i = 0; i < tokens.size(); i++) {
            const auto& token = tokens[i];
            lex_out << "[" << (i+1) << "] ";
            lex_out << "L" << token.linea << ":" << token.columna << " | ";
            
            switch (token.tipo) {
                case KEYWORD: lex_out << "KEYWORD      "; break;
                case IDENTIFICADOR: lex_out << "IDENTIFICADOR"; break;
                case NUMERO_ENTERO: lex_out << "NUM_ENTERO   "; break;
                case NUMERO_DECIMAL: lex_out << "NUM_DECIMAL  "; break;
                case CADENA: lex_out << "CADENA       "; break;
                case CARACTER: lex_out << "CARACTER     "; break;
                case OPERADOR_ARIT: lex_out << "OP_ARITM     "; break;
                case OPERADOR_REL: lex_out << "OP_RELAC     "; break;
                case IGUAL: lex_out << "ASIGNACIÓN   "; break;
                case PUNTO_COMA: lex_out << "PUNTO_COMA   "; break;
                case PARENTESIS_IZQ: lex_out << "PAREN_IZQ    "; break;
                case PARENTESIS_DER: lex_out << "PAREN_DER    "; break;
                case LLAVE_IZQ: lex_out << "LLAVE_IZQ    "; break;
                case LLAVE_DER: lex_out << "LLAVE_DER    "; break;
                default: lex_out << "OTRO         "; break;
            }
            lex_out << " | '" << token.valor << "'\n";
        }
        
        lex_out << "\n📊 Total de tokens: " << tokens.size();
        
        auto erroresLex = lexico.getErrores();
        if (!erroresLex.empty()) {
            lex_out << "\n\n⚠️ Errores léxicos:\n";
            for (const auto& err : erroresLex) {
                lex_out << "  • " << err << "\n";
            }
            resultado.errores += erroresLex.size();
        }
        
        resultado.lexico = lex_out.str();
        
        // 2. ANÁLISIS SINTÁCTICO
        AnalizadorSintactico sintactico(tokens);
        resultado.sintactico = "=== ANÁLISIS SINTÁCTICO ===\n\n" + sintactico.analizar();
        
        auto erroresSint = sintactico.getErrores();
        if (!erroresSint.empty()) {
            std::ostringstream sint_err;
            sint_err << "\n\n⚠️ Errores sintácticos:\n";
            for (const auto& err : erroresSint) {
                sint_err << "  • " << err << "\n";
            }
            resultado.sintactico += sint_err.str();
            resultado.errores += erroresSint.size();
        }
        // 3. ANÁLISIS SEMÁNTICO
        AnalizadorSemantico semantico(tokens);
        resultado.semantico = semantico.analizar();
        resultado.errores += semantico.getNumErrores();
        resultado.advertencias += semantico.getNumAdvertencias();

        // 4. VALIDACIONES FINALES
        std::ostringstream val_out;
        val_out << "═══════════════════════════════════════\n";
        val_out << "        RESULTADO DE COMPILACIÓN\n";
        val_out << "═══════════════════════════════════════\n\n";
        
        val_out << "📊 ESTADÍSTICAS:\n";
        val_out << "  • Tokens procesados: " << tokens.size() << "\n";
        val_out << "  • Líneas de código: " << (tokens.empty() ? 0 : tokens.back().linea) << "\n";
        val_out << "  • Errores: " << resultado.errores << "\n";
        val_out << "  • Advertencias: " << resultado.advertencias << "\n\n";
        
        if (resultado.errores == 0) {
            val_out << "✅ ANÁLISIS LÉXICO:     EXITOSO\n";
            val_out << "✅ ANÁLISIS SINTÁCTICO: EXITOSO\n";
            val_out << "✅ ANÁLISIS SEMÁNTICO:  EXITOSO\n\n";
            val_out << "🎉 COMPILACIÓN EXITOSA\n";
            val_out << "   El código está listo para ejecución\n";
            resultado.exitoso = true;
        } else {
            val_out << "❌ COMPILACIÓN FALLIDA\n\n";
            val_out << "Se encontraron " << resultado.errores << " error(es) que deben corregirse.\n";
            if (resultado.advertencias > 0) {
                val_out << "También hay " << resultado.advertencias << " advertencia(s).\n";
            }
            resultado.exitoso = false;
        }
        
        val_out << "\n═══════════════════════════════════════\n";
        resultado.validaciones = val_out.str();
        
    } catch (const std::exception& e) {
        resultado.validaciones = "❌ ERROR CRÍTICO: " + std::string(e.what());
        resultado.exitoso = false;
        resultado.errores++;
    }
    
    return resultado;
}


// =====================================================
// SERVIDOR WEB
// =====================================================

int main() {
    httplib::Server svr;
    svr.set_mount_point("/", "./public");

    // Endpoint para compilar
    svr.Post("/api/compilar", [](const httplib::Request& req, httplib::Response& res) {
        std::string codigo = req.body;
        
        std::cout << "\n╔══════════════════════════════════════╗" << std::endl;
        std::cout << "║  Compilando código...                ║" << std::endl;
        std::cout << "╚══════════════════════════════════════╝" << std::endl;
        std::cout << "Longitud: " << codigo.length() << " caracteres" << std::endl;
        
        ResultadoCompilacion resultado = compilar(codigo);
        
        // Escapar caracteres especiales para JSON
        auto escaparJSON = [](const std::string& str) {
            std::string escapado;
            for (char c : str) {
                switch (c) {
                    case '"': escapado += "\\\""; break;
                    case '\\': escapado += "\\\\"; break;
                    case '\n': escapado += "\\n"; break;
                    case '\r': escapado += "\\r"; break;
                    case '\t': escapado += "\\t"; break;
                    default: escapado += c;
                }
            }
            return escapado;
        };
        
        std::ostringstream json;
        json << "{\n";
        json << "  \"lexico\": \"" << escaparJSON(resultado.lexico) << "\",\n";
        json << "  \"sintactico\": \"" << escaparJSON(resultado.sintactico) << "\",\n";
        json << "  \"semantico\": \"" << escaparJSON(resultado.semantico) << "\",\n";
        json << "  \"validaciones\": \"" << escaparJSON(resultado.validaciones) << "\",\n";
        json << "  \"exitoso\": " << (resultado.exitoso ? "true" : "false") << ",\n";
        json << "  \"errores\": " << resultado.errores << ",\n";
        json << "  \"advertencias\": " << resultado.advertencias << "\n";
        json << "}";
        
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "POST, GET, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        res.set_content(json.str(), "application/json");
        
        if (resultado.exitoso) {
            std::cout << "✓ Compilación exitosa" << std::endl;
        } else {
            std::cout << "✗ Compilación con errores (" << resultado.errores << ")" << std::endl;
        }
        std::cout << std::endl;
    });

    // Manejar OPTIONS para CORS
    svr.Options("/api/compilar", [](const httplib::Request&, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "POST, GET, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        res.set_content("", "text/plain");
    });

    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗\n";
    std::cout << "║                                                ║\n";
    std::cout << "║     🚀 COMPILADOR UNIREMINSCRIPT 🚀           ║\n";
    std::cout << "║                                                ║\n";
    std::cout << "║  Servidor iniciado correctamente              ║\n";
    std::cout << "║                                                ║\n";
    std::cout << "║  📍 URL: http://localhost:8080                ║\n";
    std::cout << "║                                                ║\n";
    std::cout << "║  Tipos soportados:                             ║\n";
    std::cout << "║    • int, float, double, short, char, string   ║\n";
    std::cout << "║    • let (inferencia de tipos)                 ║\n";
    std::cout << "║                                                ║\n";
    std::cout << "║  Estructuras:                                  ║\n";
    std::cout << "║    • if, while, for                            ║\n";
    std::cout << "║                                                ║\n";
    std::cout << "║  Presiona Ctrl+C para detener                  ║\n";
    std::cout << "║                                                ║\n";
    std::cout << "╚════════════════════════════════════════════════╝\n";
    std::cout << "\nEsperando peticiones...\n\n";

    if (!svr.listen("0.0.0.0", 8080)) {
        std::cerr << "❌ Error al iniciar el servidor en el puerto 3000" << std::endl;
        std::cerr << "   Verifica que el puerto no esté ocupado" << std::endl;
        return 1;
    }
    
    return 0;
}

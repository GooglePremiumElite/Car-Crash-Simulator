//THIS WAS MAINLY CODED BY ME, BUT I USED AI TO CLEAN IT UP AND OPTIMIZE
#include <vector>
#include <string>
#include <variant>
#include <string.h>
#include <ctype.h>
#include <algorithm>
#include <iterator>
#include <iostream>
#include "enum.hpp"
#include <iostream>
#include <new>
#ifdef SINGLEP 
#define double float
#define stod stof
#endif
// The memory pool tracker counter
static size_t active_allocations = 0;
int SILENCE_ERROR = 0;
// Custom replacement for global operator new
#include <iostream>
#include <new>

static size_t interpreter_allocations = 0;
// Turn this to true RIGHT BEFORE you call Evaluate() on your main node
bool track_interpreter_allocs = false; 

enum TokenType {
    NONE, PLUS, MINUS, MUL, DIV, UNION, LPARAN, RPARAN, LBRACK, RBRACK, LBRACE, RBRACE, 
    
    INT, FLOAT, ID, TYPE, KEYWORD, EQUAL, EE, NE, LT, GT, LE, GE, SC, AND, OR, NOT, COMMA, STR, EEE, NEE, DOT
};
struct Object;
struct Interpreter;
#include <functional>
using TokenValue = std::variant<long long, double, std::string, void*, std::function<Object(Interpreter *vm, Object *x, size_t n)>>;
struct Pos {
    size_t start;
    size_t size;
    size_t col;
    size_t line;

    std::string Fname;
    std::string Code;
};
enum ErrorType {NONE_ERROR, INVALID_TOKEN, INVALID_FLOAT, EXPECTED_VALUE, EXPECTED_RPARAN, INVALID_TYPE, DIVISION_BY_ZERO, EXPECTED_ID, EXPECTED_SEMICOLON, ALREADY_DECLARED, UNDECLARED_VARIABLE, UNDEFINED_VARIABLE, EXPECTED_RBRACK, INVALID_OPERAND, INDEX_OUT_OF_RANGE, EXPECTED_RBRACE, BAD_DECL, NOT_IN_LOOP, EXPECTED_TYPE, NOT_IN_FUNC};
struct Token {
    TokenType name;
    TokenValue value;
    Pos pos;
    ErrorType error;
};
#include <fstream>
void Error(const std::string& filename, const char* source_code, const Token& token) {
    if (SILENCE_ERROR) return;
    
    std::string error_desc = "Unknown Error";
    if (token.error == INVALID_TOKEN) error_desc = "Invalid Token";
    if (token.error == INVALID_FLOAT) error_desc = "Invalid Numeric Literal";
    if (token.error == EXPECTED_VALUE) error_desc = "Expected Value not ";
    if (token.error == EXPECTED_TYPE) error_desc = "Expected Value not ";
    if (token.error == EXPECTED_RPARAN) error_desc = "Expected ')' not ";
    if (token.error == EXPECTED_RBRACK) error_desc = "Expected ']' not ";
    if (token.error == INVALID_TYPE) error_desc = "Types not Convertable ";
    if (token.error == DIVISION_BY_ZERO) error_desc = "Division by zero ";
    if (token.error == EXPECTED_ID) error_desc = "Expected Identifier not ";
    if (token.error == EXPECTED_SEMICOLON) error_desc = "Expected ';' not ";
    if (token.error == ALREADY_DECLARED) error_desc = "Variable already declared ";
    if (token.error == UNDECLARED_VARIABLE) error_desc = "Undeclared variable ";
    if (token.error == UNDEFINED_VARIABLE) error_desc = "Undefined variable :: THIS ERROR HSOULD NOT EXIST. CONTACT DEVELOPER ";
    if (token.error == INVALID_OPERAND) error_desc = "Invalid operand  ";
    if (token.error == INDEX_OUT_OF_RANGE) error_desc = "Index out of range  ";
    if (token.error == EXPECTED_RBRACE) error_desc = "Expected '}' not ";
    if (token.error == BAD_DECL) error_desc = "Declarations may not stand alone in a conditional, use a scope instead.";
    if (token.error == NOT_IN_LOOP) error_desc = "Not in loop.";
    if (token.error == NOT_IN_FUNC) error_desc = "Not in func.";

    // Pull the offending text out of the variant value slot
    std::string bad_lexeme;
    try {
        bad_lexeme = std::string(token.pos.Code).substr(token.pos.start, token.pos.size);
    } catch (std::out_of_range) {
        printf("C++ THROWN ERROR! OUT OF RANGE SUBSTR %s %zu %s", token.pos.Code.c_str(), token.pos.start, token.pos.Fname.c_str());
        abort();
    }
    // 1. Fetch the exact raw string line where the error occurred
    std::string current_line_str = "";
    size_t target_ln = token.pos.line;
    size_t current_ln = 0;
    
    const char* ptr = token.pos.Code.c_str();
    std::string accumulator = "";
    
    while (true) {
        if (*ptr == '\n' || *ptr == '\0') {
            if (current_ln == target_ln) {
                current_line_str = accumulator;
                break;
            }
            accumulator = "";
            current_ln++;
        } else {
            accumulator += *ptr;
        }
        if (*ptr == '\0') break;
        ptr++;
    }

    // 2. Format the top error banner using the extracted string literal
    std::cout << "Error(" << token.error << ") " << error_desc 
              << "'" << bad_lexeme << "':\n";
    
    // 3. Print the source code line snippet
    std::cout << "|    " << current_line_str << "\n";
    
    // 4. Generate the carets pointing to the exact error column and size
    std::cout << "|    ";
    for (size_t i = 0; i < token.pos.col; i++) {
        std::cout << " ";
    }
    for (size_t i = 0; i < token.pos.size; i++) {
        std::cout << "^";
    }
    std::cout << "\n";

    // 5. Print the target file coordinates note
    std::cout << "note: error found at " << token.pos.Fname << ":" 
              << token.pos.line+1 << "::" << token.pos.col+1 << ".\n";
    
}
#include <deque>
std::deque<std::string> FILECACHE;
std::deque<std::string> NAMECACHE;
struct Lexer {
    std::vector<Token> tokens;
    const char* code;
    size_t idx;
    size_t col;
    size_t ln;
    const char *cc;
    const char *filename;
    Lexer(const char *code_, const char *fn) {
        code = code_;
        idx = -1;
        col = -1;
        ln = 0;
        cc = code;
        filename = fn;
        
        update();
    }
    void update() {
        if (*cc == '\0') return;
        idx++;
        col++;

        cc = code + idx ;
    }
    Pos getPos(size_t s = 1) {
        return {idx-s, s, col-s, ln, filename, code};
    }
    void lex() {
        while (*cc != 0) {
            
            if (*cc == '+') {
                update();
                tokens.push_back(Token{PLUS, nullptr, getPos(), NONE_ERROR});
            }
            else if (*cc == '-') {
                update();
                tokens.push_back(Token{MINUS, nullptr, getPos(), NONE_ERROR});
            }
            else if (*cc == '*') {
                update();
                tokens.push_back(Token{MUL, nullptr, getPos(), NONE_ERROR});
            }
            else if (*cc == '#') {
                update();
                while (*cc != '\n' && *cc != '\0') update();
            }
            else if (*cc == '/') {
                update();
                tokens.push_back(Token{DIV, nullptr, getPos(), NONE_ERROR});
            }
            else if (*cc == '(') {
                update();
                tokens.push_back(Token{LPARAN, nullptr, getPos(), NONE_ERROR});
            }
            else if (*cc == ')') {
                update();
                tokens.push_back(Token{RPARAN, nullptr, getPos(), NONE_ERROR});
            }
            else if (*cc == '[') {
                update();
                tokens.push_back(Token{LBRACK, nullptr, getPos(), NONE_ERROR});
            }
            else if (*cc == ']') {
                update();
                tokens.push_back(Token{RBRACK, nullptr, getPos(), NONE_ERROR});
            }
            else if (*cc == '{') {
                update();
                tokens.push_back(Token{LBRACE, nullptr, getPos(), NONE_ERROR});
            }
            else if (*cc == '}') {
                update();
                tokens.push_back(Token{RBRACE, nullptr, getPos(), NONE_ERROR});
            }
            else if (*cc == '&') {
                update();
                if (*cc == '&') {
                    update();
                    tokens.push_back(Token{UNION, nullptr, getPos(2), NONE_ERROR});
                } else
                    tokens.push_back(Token{AND, nullptr, getPos(), NONE_ERROR});
            }
            else if (*cc == '|') {
                update();
                tokens.push_back(Token{OR, nullptr, getPos(), NONE_ERROR});
            }
            else if (*cc == ',') {
                update();
                tokens.push_back(Token{COMMA, nullptr, getPos(), NONE_ERROR});
            }
            else if (*cc == '.') {
                update();
                tokens.push_back(Token{DOT, nullptr, getPos(), NONE_ERROR});
            }
            else if (*cc == ';') {
                update();
                tokens.push_back(Token{SC, nullptr, getPos(), NONE_ERROR});
            }
            else if (*cc == '=') {
                update();
                if (*cc != '=')
                    tokens.push_back(Token{EQUAL, nullptr, getPos(), NONE_ERROR});
                else {
                    update();
                    if (*cc != '=')
                        tokens.push_back(Token{EE, nullptr, getPos(2), NONE_ERROR});
                    else {
                        update();
                        tokens.push_back(Token{EEE, nullptr, getPos(3), NONE_ERROR});
                    }


                }
            }
            else if (*cc == '!') {
                update();
                if (*cc != '=')
                    tokens.push_back(Token{NOT, nullptr, getPos(), NONE_ERROR});
                else {
                    update();
                    
                    if (*cc != '=')
                        tokens.push_back(Token{NE, nullptr, getPos(2), NONE_ERROR});
                    else {
                        update();
                        tokens.push_back(Token{NEE, nullptr, getPos(2), NONE_ERROR});
                    }

                }
            }
            else if (*cc == '<') {
                update();
                if (*cc != '=')
                    tokens.push_back(Token{LT, nullptr, getPos(), NONE_ERROR});
                else {
                    update();
                    tokens.push_back(Token{LE, nullptr, getPos(2), NONE_ERROR});

                }
            }
            else if (*cc == '>') {
                update();
                if (*cc != '=')
                    tokens.push_back(Token{GT, nullptr, getPos(), NONE_ERROR});
                else {
                    update();
                    tokens.push_back(Token{GE, nullptr, getPos(2), NONE_ERROR});

                }
            }
            else if (isalpha(*cc) || *cc == '_') {
                std::string lexeme = "";
                size_t length = 0;

                while (isalnum(*cc) || *cc == '_') {
                    lexeme += *cc;
                    length++;
                    update();
                }

                static const std::string KEYWORDS[] = {
                    "if", "for", "while", "break", "continue", "return", "struct", "C_INTERUPT", "size", "else"
                };
                static const std::string TYPES[] = {
                    "int", "float", "string", "void"
                };


                TokenType tokenName = ID; 
                if (lexeme == "import") {
                    update();
                    std::string lexeme2 = "";
                    while (*cc != '\n') {
                        lexeme2 += *cc;
                        update();
                    }
                    
                    // Check if this file has already been imported/cached
                    auto it = std::find(NAMECACHE.begin(), NAMECACHE.end(), lexeme2);
                    if (it != NAMECACHE.end()) {
                        // Optional: If you still need a Lexer instance for it even if it's cached,
                        // you can grab the corresponding content index:
                        size_t index = std::distance(NAMECACHE.begin(), it);
                        Lexer newLex = Lexer(FILECACHE[index].c_str(), NAMECACHE[index].c_str());
                        
                        newLex.lex();
                    tokens.insert(tokens.end(), newLex.tokens.begin(), newLex.tokens.end());
                    } else {
                        // First time seeing this file, read it from disk
                        std::ifstream file(lexeme2);
                        if (!file.is_open()) {
                            std::cout << "fatal error: " << lexeme2 << " does not exist!\n";
                            exit(1);
                        }
                        std::string file_content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
                        FILECACHE.push_back(file_content);
                        NAMECACHE.push_back(lexeme2);
                        Lexer newLex = Lexer(FILECACHE.back().c_str(), NAMECACHE.back().c_str());
                        newLex.lex();
                        file.close();
                    tokens.insert(tokens.end(), newLex.tokens.begin(), newLex.tokens.end()-1);
                    }
                } else {
                    if (std::find(std::begin(KEYWORDS), std::end(KEYWORDS), lexeme) != std::end(KEYWORDS)) {
                        tokenName = KEYWORD;
                    } 


                    // 4. Push the token using your retro-calculating getPos(s)
                    // Pass the lexeme string into the variant value slot
                    tokens.push_back(Token{tokenName, lexeme, getPos(length), NONE_ERROR});
                }
            } else if (*cc == '"') {
                update();
                std::string str = "";
                size_t Lst = idx;

                while (*cc != '"') {
                    // Check if the current character is a backslash
                    if (*cc == '\\') {
                        update(); // Move past the backslash to see what the escape character is
                        
                        switch (*cc) {
                            case 'n':  str += '\n'; break; // Newline
                            case 't':  str += '\t'; break; // Tab
                            case 'r':  str += '\r'; break; // Carriage return
                            case '\\': str += '\\'; break; // Literal backslash
                            case '"':  str += '"';  break; // Literal double quote
                            default:
                                // Handle unknown escape sequences (e.g., treat as literal or throw error)
                                str += '\\'; // Keeping the backslash as a fallback
                                str += *cc;
                                break;
                        }
                    } else {
                        // Normal character, just append it
                        str += *cc;
                    }
                    update();
                }
                update();
                
                tokens.push_back(Token{STR, str, getPos(idx-Lst), NONE_ERROR});
            }
            else if (isdigit(*cc)) {
                std::string lexeme = "";
                size_t length = 0;
                size_t dot_count = 0;
                bool malformed = false;

                while (isdigit(*cc) || *cc == '.' || isalpha(*cc)) {
                    if (*cc == '.') {
                        dot_count++;
                    }
                    if (isalpha(*cc)) {
                        malformed = true;
                    }

                    lexeme += *cc;
                    length++;
                    update();
                }

                Token token;
                token.pos = getPos(length);
                token.error = NONE_ERROR;

                if (malformed || dot_count > 1) {
                    token.name = NONE;
                    token.value = lexeme;
                    token.error = INVALID_FLOAT;
                    
                    Error(filename, code, token);
                } 
                else if (dot_count == 1) {
                    token.name = FLOAT;
                    token.value = std::stod(lexeme); // Convert to double for variant
                } 
                else {
                    token.name = INT;
                    token.value = std::stoll(lexeme); // Convert to unsigned long long
                }

                tokens.push_back(token);
            } else if (*cc == ' ' || *cc == '\t') update();
            else if (*cc == '\n') {

                col = -1;
                ln++;
                update();
            }
            else {
                update();
                Token token = Token{GT, std::string(cc-1).substr(0, 1), getPos(), INVALID_TOKEN};
                tokens.push_back(token);
                Error(filename, code, token);
            }
        }
        idx++;
        col++;
        tokens.push_back(Token{NONE, nullptr, getPos(1), NONE_ERROR});
    }

};
#include <memory>
enum BaseTypes {VOID_T, INT_T, FLOAT_T, CHAR_T};
enum TypeAttrType {BASE, ARRAY, POINTER, FUNCTION, REFER};
struct Type;
struct Node;
struct TypeAttr {
    enum TypeAttrType TypeAttribute;
    size_t size;
    std::vector<Node> args;
    

    
};
struct Type {
    enum BaseTypes  type;
    std::vector<TypeAttr> declarator = {};
    
    Type() : type(VOID_T), declarator() {}
    Type(enum BaseTypes b, std::vector<TypeAttr> d) : type(b), declarator(d) {}
    
    Type(const Type& other) {
        type = other.type;
        declarator = other.declarator; // Safely performs a deep-copy of the vector
    }
    
    Type& operator=(const Type& other) {
        if (this != &other) {
            type = other.type;
            declarator = other.declarator; // Safely clears and copies the vector
        }
        return *this;
    }

};
enum NodeTypes {NULL_NODE,GLOBAL_NODE_ARRAY, NODE_BUNDLE,  SCOPE_NODE, NUMBER_NODE, ACCESS_NODE, CAST_NODE, BINOP_NODE, DECL_NODE, ASSIGN_NODE, STRUCT_NODE, ARRAY_NODE, INDEX_NODE, ADDR_NODE, DEREFER_NODE, IF_NODE, WHILE_NODE, CONTINUE_NODE, BREAK_NODE, STOP_CONTINUE, RETURN_NODE, CALL_NODE, STRUCT_ACCESS_NODE, C_INTERUPT_NODE, C_CALL_NODE, SIZE_NODE};
struct Node {
    enum NodeTypes NodeType;
    Type NodeTypeOf;
    Token SourceToken;

    std::vector<Node> Children;
};

struct Parser {
    Lexer &lexer;
    Token *token;
    size_t idx;

    std::vector<std::string> TypeUnit = {"void", "int", "float", "char"};
    Parser(Lexer &lexsrc) : lexer(lexsrc) {
        token = &lexer.tokens[0];
        idx = -1;
        update();
    }
    void update() {
        if (token->name == NONE) return;
        idx++;
        token = &lexer.tokens[idx];
    }
    Node highest() {
        return union_expr();
    }
    Type ParseType() {
        std::string base = std::get<std::string>(token->value);
        update();
        Type raw;
        for (int i = 0; i < TypeUnit.size(); i++) {
            if (base == TypeUnit[i]) {
                raw.type = (enum BaseTypes)i;
            }
        }

        while (token->name == LBRACK || token->name == MUL || token->name == LPARAN || token->name == AND) {
            if (token->name == LBRACK) {
                update();
                size_t arr_size = 0;
                if (token->name == INT) {
                    arr_size = std::get<long long>(token->value);
                    update();
                }
                if (token->name != RBRACK) {
                    token->error = EXPECTED_RBRACK;
                    Error(lexer.filename,lexer.code, *token);
                    return raw;
                }
                update();
                TypeAttr arr_attr; arr_attr.TypeAttribute = ARRAY;
                arr_attr.size = arr_size;
                raw.declarator.push_back(arr_attr);
            }
            if (token->name == MUL) {
                update();
                TypeAttr arr_attr; arr_attr.TypeAttribute = POINTER;
                raw.declarator.push_back(arr_attr);
            }
            if (token->name == LPARAN) {
                update();
                std::vector<Node> stype;
                if (token->name != RPARAN) {
                    if (token->name == ID && std::find(TypeUnit.begin(),TypeUnit.end(), std::get<std::string>(token->value)) != TypeUnit.end()) {
                        token->name = TYPE;
                    }
                    if (token->name != TYPE) {
                        token->error = EXPECTED_TYPE;
                        Error(lexer.filename, lexer.code, *token);
                        return raw;
                    }
                    stype.push_back(factor());
                    if (stype.back().NodeType != DECL_NODE && stype.back().NodeType != NODE_BUNDLE) {
                        token->error = EXPECTED_TYPE;
                        Error(lexer.filename, lexer.code, *token);
                        return raw;

                    }
                    while (token->name == COMMA) {
                        update();
                        if (token->name == ID && std::find(TypeUnit.begin(),TypeUnit.end(), std::get<std::string>(token->value)) != TypeUnit.end()) {
                            token->name = TYPE;
                        }
                        if (token->name != TYPE) {
                            token->error = EXPECTED_TYPE;
                            Error(lexer.filename, lexer.code, *token);
                            return raw;
                        }
                        stype.push_back(factor());
                        if (stype.back().NodeType != DECL_NODE && stype.back().NodeType != NODE_BUNDLE) {
                            token->error = EXPECTED_TYPE;
                            Error(lexer.filename, lexer.code, *token);
                            return raw;

                        }

                    }
                    if (token->name != RPARAN) {
                        token->error = EXPECTED_RPARAN;
                        Error(lexer.filename, lexer.code, *token);
                        return raw;

                    }
                    update();
                } else {
                    update();
                }
                TypeAttr arr_attr; arr_attr.TypeAttribute = FUNCTION; arr_attr.args = stype;
                raw.declarator.push_back(arr_attr);
            }
        }
        
        return raw;
    }
    Node line(int s = 0) {
        std::vector<Node> nodes;
        nodes.push_back(highest());
        while (token->name == SC) {
            while (token->name == SC)  update();
            if ((token->name == NONE && !s) || (token->name == RBRACE && s)) break;
            nodes.push_back(highest());

        }
        if (token->name != NONE && !s) {
            token->error = EXPECTED_SEMICOLON;
            Error(lexer.filename,lexer.code, *token);
        }
        return {GLOBAL_NODE_ARRAY, {VOID_T, {}}, *token, nodes};
    }
    Node hfactor() {
        Node left = nfactor();
        while (token->name == LBRACK || token->name == LPARAN || token->name == DOT) {
            if (token->name == LBRACK) { 
                update();
                Node index = highest();
                if (token->name != RBRACK) {
                    token->error = EXPECTED_RBRACK;
                    Error(lexer.filename,lexer.code, *token);
                    return {NULL_NODE, {VOID_T, {}}, *token, {}};
                }
                Token right = *token;
                update();
                left = {INDEX_NODE, {VOID_T, {}}, *token, {left, index}};
                left.SourceToken.pos.start = left.Children[0].SourceToken.pos.start;
                left.SourceToken.pos.col = left.Children[0].SourceToken.pos.col;
                left.SourceToken.pos.size = right.pos.start + right.pos.size - left.SourceToken.pos.start;
            } 
            if (token->name == DOT) {
                update();
                if (token->name != ID){
                    token->error= EXPECTED_ID;
                    Error(lexer.filename, lexer.code, *token);
                }
                Token Ident = *token;
                Ident.pos.size = Ident.pos.size + Ident.pos.start- left.SourceToken.pos.start;
                Ident.pos.start = left.SourceToken.pos.start;
                Ident.pos.col = left.SourceToken.pos.col;
                update();
                left = {STRUCT_ACCESS_NODE, {VOID_T, {}}, Ident, {left}};
            }
            if (token->name == LPARAN) {
                update();
                std::vector<Node> args;
                if (token->name != RPARAN) {
                    args = {left, highest()};
                    while (token->name == COMMA) {
                        update();
                        args.push_back(highest());
                    }
                    if (token->name != RPARAN) {
                        token->error = EXPECTED_RPARAN;
                        Error(lexer.filename, lexer.code, *token);
                        return {NULL_NODE, {VOID_T, {}}, *token, {}};
                    }
                }else {
                    args.push_back(left);
                }
                Token right = *token;
                update();
                
                left = {CALL_NODE, {VOID_T, {}}, *token, args};
                left.SourceToken.pos.start = left.SourceToken.pos.start;
                left.SourceToken.pos.col = left.SourceToken.pos.col;
                left.SourceToken.pos.size = right.pos.start + right.pos.size - left.SourceToken.pos.start;

            }
        }

        return left;
    }
    Node nfactor() {
        if (token->name == NOT) {
            Token *provke = token;
            update();
            Node node = nfactor();
            provke->pos.size = node.SourceToken.pos.size + node.SourceToken.pos.start - provke->pos.start;
            Token fake = {INT, 0LL,provke->pos, NONE_ERROR};
            return {BINOP_NODE, {VOID_T, {}}, *provke, {{{NUMBER_NODE, {INT_T, {}}, fake, {}}, node}}};
        }
        if (token->name == AND) {
            Token *provke = token;
            update();
            Node node = nfactor();
            provke->pos.size = node.SourceToken.pos.size + node.SourceToken.pos.start - provke->pos.start;
            Token fake = {INT, 0LL,provke->pos, NONE_ERROR};
            return {ADDR_NODE, {VOID_T, {}}, *provke, {node}};

        }
        if (token->name == MUL) {
            Token *provke = token;
            update();
            Node node = nfactor();
            provke->pos.size = node.SourceToken.pos.size + node.SourceToken.pos.start - provke->pos.start;
            Token fake = {INT, 0LL,provke->pos, NONE_ERROR};
            return {DEREFER_NODE, {VOID_T, {}}, *provke, {node}};

        }
        if (token->name == MINUS) {
            Token *provke = token;
            update();
            Node node = nfactor();
            provke->pos.size = node.SourceToken.pos.size + node.SourceToken.pos.start - provke->pos.start;
            Token fake = {INT, 0LL,provke->pos, NONE_ERROR};
            return {BINOP_NODE, {VOID_T, {}}, *provke, {{NUMBER_NODE, {INT_T, {}}, fake, {}}, node}};
        }
        if (token->name == ID && std::find(TypeUnit.begin(),TypeUnit.end(), std::get<std::string>(token->value)) != TypeUnit.end()) {
            token->name = TYPE;
        }
        if (token->name == TYPE) {
            Token *copy = token;
            Type type = ParseType();
            if (token->name != ID) {
                token->error = EXPECTED_ID;
                Error(lexer.filename,lexer.code, *token);
                return  {NULL_NODE, {VOID_T, {}}, *copy, {}};
            }
            Token *identifier = token;
            update();
            if (token->name != EQUAL) {
                identifier->pos.start = copy->pos.start;
                identifier->pos.col = copy->pos.col;
                identifier->pos.size = identifier->pos.start + identifier->pos.size - copy->pos.start;
                return {DECL_NODE, type, *identifier, {}};
            }
            update();
            Node H = highest();
            Node init_val = {CAST_NODE, type, H.SourceToken,{H}};
            identifier->pos.start = copy->pos.start;
            identifier->pos.col = copy->pos.col;
            identifier->pos.size = init_val.SourceToken.pos.start + init_val.SourceToken.pos.size - copy->pos.start;
            Node A = {ACCESS_NODE, {VOID_T, {}}, *identifier, {}};
            for (int i = type.declarator.size()-1; i >= 0; i--) {
                if (type.declarator[i].TypeAttribute == REFER) {
                    A = {ADDR_NODE, {VOID_T, {}}, A.SourceToken, {A}};
                    init_val = {ADDR_NODE, {VOID_T, {}}, init_val.SourceToken, {init_val}};
                } else {
                    break;
                }
            }
        
            return {NODE_BUNDLE, {VOID_T, {}}, *identifier, {
                {DECL_NODE, type, *identifier, {}},
                {ASSIGN_NODE, {VOID_T, {}}, *identifier, {A, init_val}}
            }};

        }
        Token *copy = token;
        update();
        if (copy->name == ID) { 
            return {ACCESS_NODE, {VOID_T, {}}, *copy, {}};
        }
        if (copy->name == INT || copy->name == FLOAT) {
            enum BaseTypes Typer = INT_T;
            if (copy->name == FLOAT) Typer = FLOAT_T;
            return {NUMBER_NODE, {Typer, {}}, *copy, {}};
        }
        if (copy->name == LBRACE) {
            Node exp = line(1);
            if (token->name != RBRACE) {
                token->error = EXPECTED_RBRACE;
                Error(lexer.filename,lexer.code, *token);
                return  {NULL_NODE, {VOID_T, {}}, *copy, {}};
            }
            update();
            exp.NodeType = SCOPE_NODE;
            exp.SourceToken.pos.start = copy->pos.start;
            exp.SourceToken.pos.col = copy->pos.col;
            exp.SourceToken.pos.size = token->pos.start - copy->pos.start + token->pos.size;
            return exp;
        }
        if (copy->name == STR) {
            std::vector<Node> node = {};
            for (char k: std::get<std::string>(copy->value)) {
                Token tok = {INT, k, copy->pos, ErrorType::NONE_ERROR};
                node.push_back({NUMBER_NODE, {CHAR_T, {}}, tok, {}});
                
            }
            return {ARRAY_NODE, {CHAR_T, {}}, *copy, node};
        }
        if (copy->name == LPARAN) {
            
            if (token->name == ID && std::find(TypeUnit.begin(),TypeUnit.end(), std::get<std::string>(token->value)) != TypeUnit.end()) {
                token->name = TYPE;
            }
            if (token->name == TYPE) {
                
                Token *nname = token;
                Type type = ParseType();
                if (token->name != RPARAN) {
                    
                    token->error = EXPECTED_RPARAN;
                    Error(lexer.filename, lexer.code, *token);
                    return  {NULL_NODE, {VOID_T, {}}, *copy, {}};
                }
                update();
                Node right = factor();
                nname->pos.start = copy->pos.start;
                nname->pos.col = copy->pos.col;
                nname->pos.size = right.SourceToken.pos.size + right.SourceToken.pos.start - copy->pos.start;
                return {CAST_NODE,type, *nname, {right}};
            }
            Node exp = highest();
            if (token->name == COMMA) {
                std::vector<Node> tuple_elements = {exp};
                while (token->name == COMMA) {
                    update();
                    tuple_elements.push_back(highest());
                }
                if (token->name != RPARAN) {
                    token->error = EXPECTED_RPARAN;
                    Error(lexer.filename,lexer.code, *token);
                    return  {NULL_NODE, {VOID_T, {}}, *copy, {}};
                }
                exp.SourceToken.pos.start = copy->pos.start;
                exp.SourceToken.pos.col = copy->pos.col;
                exp.SourceToken.pos.size = token->pos.start + token->pos.size - copy->pos.start;
                update();
                return {ARRAY_NODE, {VOID_T, {}}, exp.SourceToken, tuple_elements};
             }
            if (token->name != RPARAN) {
                token->error = EXPECTED_RPARAN;
                Error(lexer.filename,lexer.code, *token);
                return  {NULL_NODE, {VOID_T, {}}, *copy, {}};
            }
            Token *RP = token;
            update();
            exp.SourceToken.pos.start = copy->pos.start;
            exp.SourceToken.pos.col = copy->pos.col;
            exp.SourceToken.pos.size = RP->pos.start - copy->pos.start + RP->pos.size;
            return exp;
        }
        if (copy->name == KEYWORD) {
            
            if (std::get<std::string>(copy->value) == "struct") {
                if (token->name != ID) {
                    token->error= EXPECTED_ID;
                    Error(lexer.filename, lexer.code,*token);
                }
                Token name = *token;
                TypeUnit.push_back(std::get<std::string>(name.value));
                update();
                copy->pos.size = name.pos.size + name.pos.start - copy->pos.start;
                Node sscope={STRUCT_NODE, {(BaseTypes)(TypeUnit.size()-1), {}}, *copy, {}};
                if (token->name == LBRACE){
                    sscope = nfactor();
                    sscope.NodeType = STRUCT_NODE;
                    sscope.NodeTypeOf.type = (BaseTypes)(TypeUnit.size()-1);
                }
                return sscope;
            }
            if (std::get<std::string>(copy->value) == "continue") {
                return {CONTINUE_NODE, {VOID_T, {}}, *copy, {}};
            }
            if (std::get<std::string>(copy->value) == "break") {
                return {BREAK_NODE, {VOID_T, {}}, *copy, {}};
            }
            if (std::get<std::string>(copy->value) == "return") {
                if (token->name == SC)
                return {RETURN_NODE, {VOID_T, {}}, *copy, {}};
                Node data = highest();
                return {RETURN_NODE, {VOID_T, {}}, *copy, {data}};

            }
            if (std::get<std::string>(copy->value) == "size") {
                Node r = factor();
                if (r.NodeType == DECL_NODE || r.NodeType == NODE_BUNDLE) {
                    r.SourceToken.error = BAD_DECL;
                    Error(lexer.filename, lexer.code, r.SourceToken);
                    return  {NULL_NODE, {VOID_T, {}}, r.SourceToken, {}};
                }
                return {SIZE_NODE, {VOID_T, {}}, *copy, {r}};

            }
            if (std::get<std::string>(copy->value) == "if") {
            Node l = highest();
            Node r = highest();
            if (r.NodeType == DECL_NODE || r.NodeType == NODE_BUNDLE) {
                r.SourceToken.error = BAD_DECL;
                Error(lexer.filename, lexer.code, r.SourceToken);
                return {NULL_NODE, {VOID_T, {}}, r.SourceToken, {}};
            }

            std::vector<Node> branches = {l, r};
            if (token->name == KEYWORD && std::get<std::string>(token->value) == "else") {
                update();
                Node e = highest();
                if (e.NodeType == DECL_NODE || e.NodeType == NODE_BUNDLE) {
                    e.SourceToken.error = BAD_DECL;
                    Error(lexer.filename, lexer.code, e.SourceToken);
                    return {NULL_NODE, {VOID_T, {}}, e.SourceToken, {}};
                }
                branches.push_back(e);
            }

            Node &last = branches.back();
            copy->pos.size = last.SourceToken.pos.start + last.SourceToken.pos.size - copy->pos.start;
            return {IF_NODE, {VOID_T, {}}, *copy, branches};
        }
                    
            if (std::get<std::string>(copy->value) == "while") {
                Node l = highest();
                Node r = highest();
                if (r.NodeType == DECL_NODE || r.NodeType == GLOBAL_NODE_ARRAY) {
                    r.SourceToken.error = BAD_DECL;
                    Error(lexer.filename, lexer.code, r.SourceToken);
                    return  {NULL_NODE, {VOID_T, {}}, r.SourceToken, {}};
                }
                copy->pos.size = r.SourceToken.pos.start + r.SourceToken.pos.size - copy->pos.size;
                return {WHILE_NODE, {VOID_T, {}}, *copy, {l, r}};
            }
            if (std::get<std::string>(copy->value) == "C_INTERUPT") {
                return {C_INTERUPT_NODE, {VOID_T, {}}, *copy};

            }
            if (std::get<std::string>(copy->value) == "for") {
                if (token->name == LPARAN) update();
                Node decl = highest();
                
                if (token->name != SC) {
                    token->error = EXPECTED_SEMICOLON;
                    Error(lexer.filename, lexer.code, *token);
                    return {NULL_NODE, {VOID_T, {}}, *token, {}};
                }
                update();
                Node cond = highest();
                if (token->name != SC) {
                    token->error = EXPECTED_SEMICOLON;
                    Error(lexer.filename, lexer.code, *token);
                    return {NULL_NODE, {VOID_T, {}}, *token, {}};
                }
                update();
                Node updater = highest();
                update();
                if (token->name == RPARAN) update();
                Node r = highest();
                if (r.NodeType == DECL_NODE || r.NodeType == NODE_BUNDLE) {
                    r.SourceToken.error = BAD_DECL;
                    Error(lexer.filename, lexer.code, r.SourceToken);
                    return  {NULL_NODE, {VOID_T, {}}, r.SourceToken, {}};
                }
                copy->pos.size = r.SourceToken.pos.start + r.SourceToken.pos.size - copy->pos.size;
                Node innerScope = {SCOPE_NODE, {VOID_T, {}}, r.SourceToken, {r, Node{STOP_CONTINUE, {VOID_T, {}}}, updater}};
                Node innerWhileScope ={WHILE_NODE, {VOID_T, {}}, *copy, {cond, innerScope}};
                return {SCOPE_NODE, {VOID_T, {}}, *copy, {decl, innerWhileScope}};
            }
        }
        
        copy->error = EXPECTED_VALUE;
        Error(lexer.filename,lexer.code, *copy);
        return {NULL_NODE, {VOID_T, {}}, *copy, {}};
    }
    Node factor() {
        Node left = hfactor();
        while (token->name == EQUAL) {
            Token op = *token;
            update();
            Node right = highest();
            token->pos.start = left.SourceToken.pos.start;
            token->pos.col = left.SourceToken.pos.col;
            token->pos.size = right.SourceToken.pos.size + right.SourceToken.pos.start - token->pos.start;
            left = {ASSIGN_NODE, {VOID_T, {}}, op, {left, right}};
        }
        return left;
    }
    Node term() {
        Node left = factor();
        while (token->name == MUL || token->name == DIV) {
            Token op = *token;
            update();
            Node right = factor();
            token->pos.start = left.SourceToken.pos.start;
            token->pos.col = left.SourceToken.pos.col;
            token->pos.size = right.SourceToken.pos.size + right.SourceToken.pos.start - token->pos.start;
            left = {BINOP_NODE, {VOID_T, {}}, op, {left, right}};
        }
        return left;
    }
    Node expr() {
        Node left = term();
        while (token->name == PLUS || token->name == MINUS) {
            Token op = *token;
            update();
            Node right = term();
            token->pos.start = left.SourceToken.pos.start;
            token->pos.col = left.SourceToken.pos.col;
            token->pos.size = right.SourceToken.pos.size + right.SourceToken.pos.start - token->pos.start;
            left = {BINOP_NODE, {VOID_T, {}}, op, {left, right}};
        }
        return left;
    }
    Node rela_expr() {
        Node left = expr();
        while (token->name == GE || token->name == GT || token->name == LT || token->name == LE) {
            Token op = *token;
            update();
            Node right = expr();
            token->pos.start = left.SourceToken.pos.start;
            token->pos.col = left.SourceToken.pos.col;
            token->pos.size = right.SourceToken.pos.size + right.SourceToken.pos.start - token->pos.start;
            left = {BINOP_NODE, {VOID_T, {}}, op, {left, right}};
        }
        return left;
    }
    Node comp_expr() {
        Node left = rela_expr();
        while (token->name == EE || token->name == NE || token->name == EEE || token->name == NEE) {
            Token op = *token;
            update();
            Node right = rela_expr();
            token->pos.start = left.SourceToken.pos.start;
            token->pos.col = left.SourceToken.pos.col;
            token->pos.size = right.SourceToken.pos.size + right.SourceToken.pos.start - token->pos.start;
            left = {BINOP_NODE, {VOID_T, {}}, op, {left, right}};
        }
        return left;
    }
    Node and_expr() {
        Node left = comp_expr();
        while (token->name == AND) {
            Token op = *token;
            update();
            Node right = comp_expr();
            token->pos.start = left.SourceToken.pos.start;
            token->pos.col = left.SourceToken.pos.col;
            token->pos.size = right.SourceToken.pos.size + right.SourceToken.pos.start - token->pos.start;
            left = {BINOP_NODE, {VOID_T, {}}, op, {left, right}};
        }
        return left;
    }
    Node or_expr() {
        Node left = and_expr();
        while (token->name == OR) {
            Token op = *token;
            update();
            Node right = and_expr();
            token->pos.start = left.SourceToken.pos.start;
            token->pos.col = left.SourceToken.pos.col;
            token->pos.size = right.SourceToken.pos.size + right.SourceToken.pos.start - token->pos.start;
            left = {BINOP_NODE, {VOID_T, {}}, op, {left, right}};
        }
        return left;
    }
    Node union_expr() {
        Node left = or_expr();
        while (token->name == UNION) {
            Token op = *token;
            update();
            Node right = or_expr();
            token->pos.start = left.SourceToken.pos.start;
            token->pos.col = left.SourceToken.pos.col;
            token->pos.size = right.SourceToken.pos.size + right.SourceToken.pos.start - token->pos.start;
            left = {BINOP_NODE, {VOID_T, {}}, op, {left, right}};
        }
        return left;
    }
    
};
template <typename... Ts>
void print_variant(const std::variant<Ts...>& v) {
    std::visit(
        [](const auto& value) {
            std::cout << value;
        },
        v
    );
}
#include <unordered_map>
int is_valid_cast(Type To, Type From) {
    bool to_has_pointer = false;
    bool to_has_refer = false;
    for (const auto& attr : To.declarator) {
        if (attr.TypeAttribute == POINTER) to_has_pointer = true;
        if (attr.TypeAttribute == REFER) to_has_refer = true;
    }

    bool from_has_refer = false;
    for (const auto& attr : From.declarator) {
        if (attr.TypeAttribute == REFER) from_has_refer = true;
    }

    if (To.declarator.size() == From.declarator.size()) {
        bool has_pointer_or_ref = false;
        for (size_t i = 0; i < To.declarator.size(); ++i) {
            if (To.declarator[i].TypeAttribute != From.declarator[i].TypeAttribute) return 0;
            if (To.declarator[i].TypeAttribute == ARRAY) {
                if (To.declarator[i].size != 0 && From.declarator[i].size != 0 && 
                    To.declarator[i].size != From.declarator[i].size) {
                    return 0;
                }
            }
            if (To.declarator[i].TypeAttribute == POINTER || To.declarator[i].TypeAttribute == REFER) {
                has_pointer_or_ref = true;
            }
        }
        if (has_pointer_or_ref) {
            return (To.type == From.type); 
        }
        if (To.type == From.type) return 1;
        if ((To.type == FLOAT_T && From.type == INT_T) || (To.type == INT_T && From.type == FLOAT_T)) return 1;
        if ((To.type == CHAR_T && From.type == INT_T) || (To.type == INT_T && From.type == CHAR_T)) return 1;
        return 0;
    }

    if (to_has_refer || from_has_refer) {
        return (To.type == From.type); 
    }

    if (To.declarator.size() > From.declarator.size()) {
        size_t diff = To.declarator.size() - From.declarator.size();
        bool shapes_match = true;
        for (size_t i = 0; i < From.declarator.size(); ++i) {
            if (To.declarator[diff + i].TypeAttribute != From.declarator[i].TypeAttribute) {
                shapes_match = false;
                break;
            }
            if (To.declarator[diff + i].TypeAttribute == ARRAY) {
                if (To.declarator[diff + i].size != 0 && From.declarator[i].size != 0 && 
                    To.declarator[diff + i].size != From.declarator[i].size) {
                    shapes_match = false;
                    break;
                }
            }
        }
        if (shapes_match) {
            if (To.type == From.type) return 1;
            if (!to_has_pointer && ((To.type == FLOAT_T && From.type == INT_T) || (To.type == INT_T && From.type == FLOAT_T))) return 1;
            if (!to_has_pointer && ((To.type == CHAR_T && From.type == INT_T) || (To.type == INT_T && From.type == CHAR_T))) return 1;
        }
    }

    return 0;
}
Type Promote(Type A, Type B) {
    Type PureA = A;
    Type PureB = B;

    std::vector<TypeAttr> clean_decl_A;
    for (const auto& attr : PureA.declarator) {
        if (attr.TypeAttribute != REFER) {
            clean_decl_A.push_back(attr);
        }
    }
    PureA.declarator = clean_decl_A;

    std::vector<TypeAttr> clean_decl_B;
    for (const auto& attr : PureB.declarator) {
        if (attr.TypeAttribute != REFER) {
            clean_decl_B.push_back(attr);
        }
    }
    PureB.declarator = clean_decl_B;

    Type Result;

    if (PureA.declarator.size() > 0 && PureB.declarator.size() > 0) {
        if (PureA.declarator.size() != PureB.declarator.size()) return A; 
        for (size_t i = 0; i < PureA.declarator.size(); ++i) {
            if (PureA.declarator[i].TypeAttribute != PureB.declarator[i].TypeAttribute) {
                return A;
            }
            if (PureA.declarator[i].TypeAttribute == ARRAY) {
                if (PureA.declarator[i].size != 0 && PureB.declarator[i].size != 0 && 
                    PureA.declarator[i].size != PureB.declarator[i].size) {
                    return A;
                }
            }
        }
        Result.declarator = PureA.declarator;
        for (size_t i = 0; i < PureA.declarator.size(); ++i) {
            if (Result.declarator[i].TypeAttribute == ARRAY && Result.declarator[i].size == 0) {
                Result.declarator[i].size = PureB.declarator[i].size;
            }
        }
    } 
    else if (PureA.declarator.size() > 0) {
        if (PureA.declarator[0].TypeAttribute == ARRAY) {
            bool has_pointer = false;
            for (const auto& attr : PureA.declarator) {
                if (attr.TypeAttribute == POINTER) {
                    has_pointer = true;
                    break;
                }
            }
            if (!has_pointer) {
                Result.declarator = PureA.declarator;
            } else {
                return A;
            }
        } else if (PureA.declarator[0].TypeAttribute == POINTER) {
            if (PureB.type == INT_T && PureB.declarator.empty()) {
                Result.declarator = PureA.declarator;
            } else {
                return A;
            }
        }
    } 
    else if (PureB.declarator.size() > 0) {
        if (PureB.declarator[0].TypeAttribute == ARRAY) {
            bool has_pointer = false;
            for (const auto& attr : PureB.declarator) {
                if (attr.TypeAttribute == POINTER) {
                    has_pointer = true;
                    break;
                }
            }
            if (!has_pointer) {
                Result.declarator = PureB.declarator;
            } else {
                return A;
            }
        } else if (PureB.declarator[0].TypeAttribute == POINTER) {
            if (PureA.type == INT_T && PureA.declarator.empty()) {
                Result.declarator = PureB.declarator;
            } else {
                return A;
            }
        }
    }

    if ((PureA.type == INT_T && PureB.type == FLOAT_T) || (PureA.type == FLOAT_T && PureB.type == INT_T)) {
        Result.type = FLOAT_T;
    } else 
    if (PureA.type == CHAR_T && PureB.type == INT_T || (PureA.type == INT_T && PureB.type == CHAR_T)) {
        Result.type = INT_T;
    } else
    {
        Result.type = PureA.type;
    }

    return Result;
}

struct TypePos {
    Type T;
    size_t x;
};
struct TOrderedMap {
    std::unordered_map<std::string, TypePos> map;
    std::vector<std::string> keys;

    void insert(const std::string& key, const TypePos& value) {
        map[key] = value;
        keys.push_back(key);
    }

    TypePos* find(const std::string& key) {
        auto it = map.find(key);
        return (it != map.end()) ? &it->second : nullptr;
    }
};

struct T_aligner {
    size_t n;
    size_t a;

    TOrderedMap positions;
};
struct View {
    size_t size;
    void *ptr;
};
size_t GetSizeOfRaw(Type p, const std::vector<T_aligner> &T_array){
    size_t sz = 0;
    sz = T_array[p.type].n;
    for (TypeAttr &n: p.declarator) {
        if (n.TypeAttribute == ARRAY) {
            sz *= n.size;
            if (n.size == 0) {
                sz = sizeof(View);
            }
        }
        if (n.TypeAttribute == FUNCTION) {
            sz = sizeof(void (*)(void));
        }
        if (n.TypeAttribute == POINTER) {
            sz = sizeof(void*);
        }
    }
    return sz;
}
Type strip(Type A) {
    A.type = INT_T;

    auto& decl = A.declarator;
    ptrdiff_t last_target_idx = -1;

    for (ptrdiff_t i = static_cast<ptrdiff_t>(decl.size()) - 1; i >= 0; --i) {
        if (decl[i].TypeAttribute == FUNCTION || decl[i].TypeAttribute == POINTER) {
            last_target_idx = i;
            break;
        }
    }

    if (last_target_idx != -1) {
        decl.erase(decl.begin() + last_target_idx, decl.end());
    }
    return A;
}
struct Interpreter;
void (*Cfn)(Interpreter *interp);
void C_InteruptHandler(void (*A)(Interpreter *interp)) {
    Cfn = A;
}
void print_Type(Type p) {
    printf("%s", std::string(magic_enum::enum_name(p.type)).c_str());
    if (p.type>= 4)
        printf("T_%i", p.type);
    for (TypeAttr &n: p.declarator) {
        if (n.TypeAttribute == ARRAY) {
            printf("[%zu]", n.size);
        }
        if (n.TypeAttribute == FUNCTION) {
            printf("(");
            for (Node x: n.args) {
                print_Type(x.NodeTypeOf);
                printf(", ");
            }
            printf(")");
        }
        if (n.TypeAttribute == POINTER) {
            printf("*");
        }
        if (n.TypeAttribute == REFER) {
            printf("&");
        }
    }
}
std::string get_Type_String(Type p) {
    std::string result = "";
    result += std::string(magic_enum::enum_name(p.type));
    
    if (p.type >= 4) {
        result += "T_" + std::to_string(p.type);
    }
    
    for (TypeAttr &n : p.declarator) {
        if (n.TypeAttribute == ARRAY) {
            result += "[" + std::to_string(n.size) + "]";
        }
        if (n.TypeAttribute == FUNCTION) {
            result += "(";
            for (size_t i = 0; i < n.args.size(); ++i) {
                result += get_Type_String(n.args[i].NodeTypeOf);
                result += ", ";
            }
            result += ")";
        }
        if (n.TypeAttribute == POINTER) {
            result += "*";
        }
    }
    return result;
}
#include <algorithm>
struct TypeChecker {
    std::vector<std::unordered_map<std::string, Type>> scope = {{}};
    const char *filename;
    const char *code;
    std::vector<T_aligner> T_array = {{0, 0}, {sizeof(long long), alignof(long long)}, {sizeof(double), alignof(double)}, {sizeof(char), alignof(char)}};
    size_t Large = 0;
    bool has_error = false;

    void report_error(Token token, ErrorType err, const std::string& extra_detail = "") {
        has_error = true;
        token.error = err;
        if (!extra_detail.empty()) {
            token.value = extra_detail;
        }
        Error(filename, code, token);
    }

    size_t GetSizeOf(Type n) {
        return GetSizeOfRaw(n, T_array);
    }

    void Check3(Node &x) {
        for (Node &n: x.Children) {
            if (GetSizeOf(n.NodeTypeOf) > Large) {
                Large = GetSizeOf(n.NodeTypeOf);
            }
            Check3(n);
        }
    }
    void Check2(Node& x, int fargs = 0) {
        for (TypeAttr& x: x.NodeTypeOf.declarator) {
            if (x.TypeAttribute== FUNCTION) {
                for (Node &J: x.args) {
                    Check2(J, 1);
                }
            }
        }
        if (!x.NodeTypeOf.declarator.empty()) {
                int Nnum = 0;
                while (!x.NodeTypeOf.declarator.empty() && x.NodeTypeOf.declarator.back().TypeAttribute == REFER) {
                    Nnum++;
                    x.NodeTypeOf.declarator.pop_back();
                }
                Node d = x;
                for (int y = 0; y < Nnum; y++) {
                    TypeAttr S;
                    S.TypeAttribute = POINTER;
                    x.NodeTypeOf.declarator.push_back(S);
                }
                if (!fargs){
                    Type declcopy = x.NodeTypeOf;
                    for (int z = 0; z < Nnum; z++) {
                        declcopy.declarator.pop_back();
                        x = {DEREFER_NODE, declcopy, x.SourceToken, {x}};
                    }
                }
            }
        for (Node &n: x.Children) {
            Check2(n);
        }
    }
    void Check4(Node& x) {
        x.NodeTypeOf.declarator.erase(
            std::remove_if(x.NodeTypeOf.declarator.begin(), x.NodeTypeOf.declarator.end(), [](TypeAttr x) {
                return x.TypeAttribute == REFER;
            }), x.NodeTypeOf.declarator.end()
        );
        for (Node &n : x.Children) {
            Check4(n);
        }
    }

    void MangleLValue(Node* x) {
        if (!x) return;

        if (x->NodeType == ADDR_NODE || x->NodeType == DEREFER_NODE || x->NodeType == INDEX_NODE) {
            if (!x->Children.empty()) {
                MangleLValue(&x->Children[0]);
            }
            return;
        }

        if (x->NodeType == STRUCT_ACCESS_NODE) {
            if (!x->Children.empty()) {
                MangleLValue(&x->Children[0]);
            }
            return;
        }

        if (x->NodeType == ACCESS_NODE) {
            std::string original_name = std::get<std::string>(x->SourceToken.value);
            if (original_name.empty() || original_name.back() == ')') {
                return;
            }

            for (int i = scope.size() - 1; i >= 0; i--) {
                if (scope[i].find(original_name) != scope[i].end()) {
                    return; 
                }
                for (const auto& pair : scope[i]) {
                    size_t paren_pos = pair.first.find('(');
                    std::string unmangled = (paren_pos != std::string::npos) ? pair.first.substr(0, paren_pos) : pair.first;
                    if (unmangled == original_name) {
                        x->SourceToken.value = pair.first;
                        return;
                    }
                }
            }
        }
    }

    bool IsReferenceTarget(Node &x) {
        Node* current = &x;
        while (current->NodeType == ADDR_NODE || current->NodeType == DEREFER_NODE || 
               current->NodeType == INDEX_NODE || current->NodeType == STRUCT_ACCESS_NODE) {
            if (current->Children.empty()) return false;
            current = &current->Children[0];
        }
        
        if (current->NodeType == ACCESS_NODE) {
            std::string base_name = std::get<std::string>(current->SourceToken.value);
            size_t base_paren = base_name.find('(');
            std::string clean_base = (base_paren != std::string::npos) ? base_name.substr(0, base_paren) : base_name;

            for (int i = scope.size() - 1; i >= 0; i--) {
                if (scope[i].find(base_name) != scope[i].end()) {
                    Type t = scope[i][base_name];
                    return !t.declarator.empty() && t.declarator.back().TypeAttribute == REFER;
                }
                for (const auto& pair : scope[i]) {
                    size_t paren_pos = pair.first.find('(');
                    std::string unmangled = (paren_pos != std::string::npos) ? pair.first.substr(0, paren_pos) : pair.first;
                    if (unmangled == clean_base) {
                        return !pair.second.declarator.empty() && pair.second.declarator.back().TypeAttribute == REFER;
                    }
                }
            }
        }
        return false;
    }

    bool IsLValue(Node &x) {
        if (x.NodeType == ACCESS_NODE || x.NodeType == DEREFER_NODE || x.NodeType == INDEX_NODE) {
            return true;
        }
        if (x.NodeType == STRUCT_ACCESS_NODE) {
            return IsLValue(x.Children[0]);
        }
        if (x.NodeType == ADDR_NODE) {
            return true;
        }
        return false;
    }

    void Check(Node &x) {
        if (x.NodeType == SCOPE_NODE) {
            scope.push_back(std::unordered_map<std::string, Type>());
            for (Node &n: x.Children) {
                Check(n);
            }
            scope.pop_back();
            return;
        }
        if (x.NodeType == SIZE_NODE) {
        
            Check(x.Children[0]);
            if (x.Children[0].NodeTypeOf.declarator.empty() || x.Children[0].NodeTypeOf.declarator.back().TypeAttribute != ARRAY) {
                report_error(x.Children[0].SourceToken, INVALID_OPERAND, "Expected Array");
            }
            x.NodeTypeOf = (Type){INT_T, {}};

        }
        if (x.NodeType == STRUCT_NODE) {
            T_aligner ALIGNER = {0, 0, {}};
            size_t alignment = 0;
            size_t spot = 0;
            std::unordered_map<std::string, TypePos> duplicate_check;

            scope.push_back(std::unordered_map<std::string, Type>());
            for (Node &n : x.Children) {
                Check(n);
                if (has_error) {
                    scope.pop_back();
                    return;
                }
                std::string field_name = std::get<std::string>(n.SourceToken.value);
                if (duplicate_check.find(field_name) != duplicate_check.end()) {
                    report_error(n.SourceToken, ALREADY_DECLARED, field_name);
                    scope.pop_back();
                    return;
                }
                alignment = std::max(T_array[n.NodeTypeOf.type].a, alignment);
                size_t aligned_div = T_array[n.NodeTypeOf.type].a != 0 ? T_array[n.NodeTypeOf.type].a : 1;
                while (spot % aligned_div != 0) {
                    spot += 1;
                }
                duplicate_check[field_name] = TypePos{n.NodeTypeOf, spot};
                ALIGNER.positions.insert(field_name, TypePos{n.NodeTypeOf, spot});
                spot += GetSizeOf(n.NodeTypeOf);
            }
            scope.pop_back();

            ALIGNER.n = spot;
            ALIGNER.a = alignment;
            T_array.push_back(ALIGNER);
            return;
        }
        if (x.NodeType == STRUCT_ACCESS_NODE) {
            Check(x.Children[0]);
            if (x.Children[0].NodeTypeOf.type < 4 || !x.Children[0].NodeTypeOf.declarator.empty()) {
                report_error(x.SourceToken, INVALID_TYPE, "Left-hand side of dot-accessor must be a direct Struct type");
                return;
            }
            if (std::holds_alternative<long long int>(x.SourceToken.value)) return;
            std::string value = std::get<std::string>(x.SourceToken.value);
            int worked = 0;
            std::string atmo;
            size_t y = 0;
            size_t i = 0;
            size_t struct_idx = x.Children[0].NodeTypeOf.type;

            if (struct_idx >= T_array.size()) {
                report_error(x.SourceToken, INVALID_TYPE, "Unknown struct definition index");
                return;
            }

            for (std::string &n : T_array[struct_idx].positions.keys) {
                if (n == value) {
                    worked = 1;
                    atmo = n;
                    y = i;
                }
                i++;
            }

            if (!worked) {
                report_error(x.SourceToken, UNDECLARED_VARIABLE, value);
                return;
            }
            x.SourceToken.value = (long long int)(y);
            x.NodeTypeOf = (T_array[struct_idx].positions.map[atmo].T);
            return;
        }
        if (x.NodeType == NODE_BUNDLE) {
            for (Node &n: x.Children) {
                Check(n);
            }                
            return;
        }
        if (x.NodeType == GLOBAL_NODE_ARRAY) {
            for (Node &n: x.Children) {
                Check(n);
            }                
            return;
        }
        if (x.NodeType == IF_NODE) {
    Check(x.Children[0]);
    if (x.Children[0].NodeTypeOf.type != INT_T || !x.Children[0].NodeTypeOf.declarator.empty()) {
        report_error(x.Children[0].SourceToken, INVALID_TYPE, "Conditional expression must evaluate to an integer type");
        return;
    }
    Check(x.Children[1]);
    if (x.Children.size() > 2) {
        Check(x.Children[2]);
    }
    return;
}
if (x.NodeType == WHILE_NODE) {
    Check(x.Children[0]);
    if (x.Children[0].NodeTypeOf.type != INT_T || !x.Children[0].NodeTypeOf.declarator.empty()) {
        report_error(x.Children[0].SourceToken, INVALID_TYPE, "Conditional expression must evaluate to an integer type");
        return;
    }
    Check(x.Children[1]);
    return;
}
        if (x.NodeType == CALL_NODE) {
            for (size_t i = 1; i < x.Children.size(); i++) {
                Check(x.Children[i]);
            }

            if (x.Children[0].NodeType == ACCESS_NODE) {
                std::string base_name = std::get<std::string>(x.Children[0].SourceToken.value);
                size_t base_paren_pos = base_name.find('(');
                std::string clean_base = (base_paren_pos != std::string::npos) ? base_name.substr(0, base_paren_pos) : base_name;

                bool resolved = false;
                for (int i = scope.size() - 1; i >= 0; i--) {
                    std::string best_mangled_name = "";
                    Type best_type;
                    bool match_found = false;

                    for (const auto& pair : scope[i]) {
                        size_t paren_pos = pair.first.find('(');
                        std::string unmangled = (paren_pos != std::string::npos) ? pair.first.substr(0, paren_pos) : pair.first;

                        if (unmangled == clean_base) {
                            Type candidate_type = pair.second;
                            if (!candidate_type.declarator.empty() && candidate_type.declarator.back().TypeAttribute == FUNCTION) {
                                const auto& func_attr = candidate_type.declarator.back();
                                if (func_attr.args.size() == x.Children.size() - 1) {
                                    bool compatible = true;
                                    for (size_t j = 0; j < func_attr.args.size(); j++) {
                                        if (!is_valid_cast(func_attr.args[j].NodeTypeOf, x.Children[j+1].NodeTypeOf)) {
                                            compatible = false;
                                            break;
                                        }
                                    }
                                    if (compatible) {
                                        best_mangled_name = pair.first;
                                        best_type = candidate_type;
                                        match_found = true;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                    if (match_found) {
                        x.Children[0].SourceToken.value = best_mangled_name;
                        x.Children[0].NodeTypeOf = best_type;
                        resolved = true;
                        break;
                    }
                }
            }

            Check(x.Children[0]);
            Node& target = x.Children[0];

            bool is_callable = false;
            const TypeAttr* func_attr = nullptr;

            if (!target.NodeTypeOf.declarator.empty() && target.NodeTypeOf.declarator.back().TypeAttribute == FUNCTION) {
                is_callable = true;
                func_attr = &target.NodeTypeOf.declarator.back();
            } else if (target.NodeTypeOf.declarator.size() > 1 && 
                       target.NodeTypeOf.declarator.back().TypeAttribute == REFER && 
                       target.NodeTypeOf.declarator[target.NodeTypeOf.declarator.size() - 2].TypeAttribute == FUNCTION) {
                is_callable = true;
                func_attr = &target.NodeTypeOf.declarator[target.NodeTypeOf.declarator.size() - 2];
            }

            if (!is_callable || func_attr == nullptr) {
                report_error(target.SourceToken, INVALID_TYPE, "Expression is not a callable function");
                return;
            }

            size_t expected_args = func_attr->args.size();
            size_t given_args = x.Children.size() - 1;

            if (expected_args != given_args) {
                report_error(x.SourceToken, INVALID_TYPE, "Argument count mismatch: expected " + std::to_string(expected_args) + " but got " + std::to_string(given_args));
                return;
            }
            
            for (size_t i = 1; i < x.Children.size(); i++) {
                Type expected_t = func_attr->args[i - 1].NodeTypeOf;
                x.Children[i] = Node{CAST_NODE, expected_t, x.Children[i].SourceToken, {x.Children[i]}};
                Check(x.Children[i]);
            }

            x.NodeTypeOf = target.NodeTypeOf;
            int refs = 0;
            while (!x.NodeTypeOf.declarator.empty() && x.NodeTypeOf.declarator.back().TypeAttribute == REFER) {
                x.NodeTypeOf.declarator.pop_back();
                refs++;
            }
            if (!x.NodeTypeOf.declarator.empty() && x.NodeTypeOf.declarator.back().TypeAttribute == FUNCTION) {
                x.NodeTypeOf.declarator.pop_back();
            }
            return;
        }
        if (x.NodeType == INDEX_NODE) {
            Check(x.Children[0]);
            Check(x.Children[1]);

            Type base_type = x.Children[0].NodeTypeOf;
            Type idx_type = x.Children[1].NodeTypeOf;

            if (base_type.declarator.empty() || 
                (base_type.declarator.back().TypeAttribute != ARRAY && base_type.declarator.back().TypeAttribute != POINTER)) {
                report_error(x.Children[0].SourceToken, INVALID_TYPE, "Index brackets can only be applied to arrays or pointer reference addresses");
                return;
            }

            if (idx_type.type != INT_T || !idx_type.declarator.empty()) {
                report_error(x.Children[1].SourceToken, INVALID_TYPE, "Subscript index must be a numeric integer");
                return;
            }

            x.NodeTypeOf = base_type;
            x.NodeTypeOf.declarator.pop_back(); 
            return;
        }
        if (x.NodeType == DECL_NODE) {
            std::string raw_name = std::get<std::string>(x.SourceToken.value);
            if (scope[scope.size()-1].find(raw_name) != scope[scope.size()-1].end()) {
                report_error(x.SourceToken, ALREADY_DECLARED, raw_name);
                return;
            }

            bool is_func_def = false;
            if (!x.NodeTypeOf.declarator.empty() && x.NodeTypeOf.declarator.back().TypeAttribute == FUNCTION) {
                is_func_def = true;
                for (const auto& attr : x.NodeTypeOf.declarator) {
                    if (attr.TypeAttribute == POINTER) {
                        is_func_def = false;
                    }
                    if (attr.TypeAttribute == FUNCTION) {
                        is_func_def = 1;
                    }
                }
            }

            if (is_func_def) {
                const TypeAttr* func_attr = nullptr;
                for (auto it = x.NodeTypeOf.declarator.rbegin(); it != x.NodeTypeOf.declarator.rend(); ++it) {
                    if (it->TypeAttribute == FUNCTION) {
                        func_attr = &(*it);
                        break;
                    }
                }
                if (func_attr != nullptr) {
                    std::string signature_suffix = "(";
                    for (size_t i = 0; i < func_attr->args.size(); ++i) {
                        signature_suffix += get_Type_String(func_attr->args[i].NodeTypeOf);
                        signature_suffix += ", ";
                    }
                    signature_suffix += ")";
                    x.SourceToken.value = raw_name + signature_suffix;
                }
            }

            scope[scope.size()-1].insert(std::make_pair(std::get<std::string>(x.SourceToken.value), x.NodeTypeOf));
            return;
        }
        if (x.NodeType == ARRAY_NODE) {
            if (x.Children.empty()) {
                report_error(x.SourceToken, INVALID_TYPE, "Empty arrays are not supported");
                return;
            }
            Check(x.Children[0]);
            Type base_type = x.Children[0].NodeTypeOf;
            for (Node &n: x.Children) {
                Check(n);
                if (!is_valid_cast(base_type, n.NodeTypeOf)) {
                    report_error(n.SourceToken, INVALID_TYPE, "All elements in array constructor must share matching or compatible types");
                    return;
                }
                n = {CAST_NODE, base_type, n.SourceToken, {n}};
                Check(n);
            }
            x.NodeTypeOf = base_type;
            x.NodeTypeOf.declarator.push_back({ARRAY, x.Children.size(), {}}); 
            return;
        }
        if (x.NodeType == ACCESS_NODE) {
            std::string base_name = std::get<std::string>(x.SourceToken.value);
            size_t base_paren_pos = base_name.find('(');
            std::string clean_base = (base_paren_pos != std::string::npos) ? base_name.substr(0, base_paren_pos) : base_name;

            for (int i = scope.size()-1; i >= 0; i--) {
                if (scope[i].find(base_name) != scope[i].end()) {
                    x.NodeTypeOf = scope[i][base_name];
                    return;
                }
                
                for (const auto& pair : scope[i]) {
                    size_t paren_pos = pair.first.find('(');
                    std::string unmangled = (paren_pos != std::string::npos) ? pair.first.substr(0, paren_pos) : pair.first;
                    
                    if (unmangled == clean_base) {
                        x.NodeTypeOf = pair.second;
                        x.SourceToken.value = pair.first;
                        return;
                    }
                }
            }
            report_error(x.SourceToken, UNDECLARED_VARIABLE, base_name);
            return;
        }
        if (x.NodeType == RETURN_NODE) {
            bool found_ret = false;
            Type ret_type;

            for (auto it = scope.rbegin(); it != scope.rend(); ++it) {
                auto found = it->find("^^^ret");
                if (found != it->end()) {
                    ret_type = found->second;
                    found_ret = true;
                    break; 
                }
            }

            if (!found_ret) {
                report_error(x.SourceToken, NOT_IN_FUNC);
            } else {
                if (x.Children.size() > 0) {
                    Check(x.Children[0]);
                    if (!is_valid_cast(ret_type, x.Children[0].NodeTypeOf)) {
                        report_error(x.Children[0].SourceToken, INVALID_TYPE, "Return statement value type does not match function signature return type");
                        return;
                    }
                    x.Children[0] = Node{CAST_NODE, ret_type, x.SourceToken, {x.Children[0]}};
                    Check(x.Children[0]);
                } else if (ret_type.type != VOID_T || !ret_type.declarator.empty()) {
                    report_error(x.SourceToken, INVALID_TYPE, "Function signature expects a non-void return statement evaluation value");
                }
            }
            return;
        }
        if (x.NodeType == ASSIGN_NODE) {
            Check(x.Children[0]);
            Check(x.Children[1]);

            if (!IsLValue(x.Children[0])) {
                report_error(x.Children[0].SourceToken, INVALID_OPERAND, "Cannot assign to a read-only non-lvalue expression");
                return;
            }

            Type lhs_type = x.Children[0].NodeTypeOf;
            Type rhs_type = x.Children[1].NodeTypeOf;

            x.Children[1] = {CAST_NODE, lhs_type, x.Children[1].SourceToken, {x.Children[1]}};
            x.NodeTypeOf = lhs_type;
            
            return;
        }
        if (x.NodeType == ADDR_NODE) {
            Check(x.Children[0]);
            if (!IsLValue(x.Children[0])) {
                report_error(x.Children[0].SourceToken, INVALID_OPERAND, "Reference address-of operator requires an assignable lvalue variable target");
                return;
            }
            x.NodeTypeOf = x.Children[0].NodeTypeOf;
            x.NodeTypeOf.declarator.push_back({POINTER}); 
            return;
        }
        if (x.NodeType == DEREFER_NODE) {
            Check(x.Children[0]);
            Type target_type = x.Children[0].NodeTypeOf;
            if (target_type.declarator.empty() || target_type.declarator.back().TypeAttribute != POINTER) {
                report_error(x.Children[0].SourceToken, INVALID_TYPE, "Dereferencing '*' operator can only be applied to a pointer address type");
                return;
            }
            x.NodeTypeOf = target_type;
            x.NodeTypeOf.declarator.pop_back(); 
            return;
        }
        if (x.NodeType == NUMBER_NODE) {
            return;
        }
        if (x.NodeType == CAST_NODE) {
            Type S = x.NodeTypeOf;
            if (x.Children[0].NodeType == ARRAY_NODE && (x.NodeTypeOf.type >= 4 || x.NodeTypeOf.declarator.empty())) {
                x.Children[0].NodeTypeOf = x.NodeTypeOf;
                for (int y = 0; y < x.Children[0].Children.size(); y++) {
                    Check(x.Children[0].Children[y]);
                    size_t struct_idx = x.NodeTypeOf.type;
                    
                    if (struct_idx >= T_array.size() || y >= T_array[struct_idx].positions.keys.size()) {
                        report_error(x.Children[0].Children[y].SourceToken, INVALID_TYPE, "Struct initialization field-count mapping mismatch");
                        return;
                    }
                    std::string key = T_array[struct_idx].positions.keys[y];
                    Type expected_field = T_array[struct_idx].positions.map[key].T;

                    if (!is_valid_cast(expected_field, x.Children[0].Children[y].NodeTypeOf)) {
                        report_error(x.Children[0].Children[y].SourceToken, INVALID_TYPE, "Struct initializer fields mapping holds mismatching values");
                        return;
                    }

                    x.Children[0].Children[y] = Node{CAST_NODE, expected_field, x.Children[0].Children[y].SourceToken, {x.Children[0].Children[y]}};
                    Check(x.Children[0].Children[y]);
                }
                return;
            }
            if (x.Children[0].NodeType == SCOPE_NODE && x.NodeTypeOf.declarator.size() > 0 && x.NodeTypeOf.declarator.back().TypeAttribute == FUNCTION) {
                S.declarator.pop_back();
                scope.push_back(std::unordered_map<std::string, Type>());
                scope.back().insert(std::pair<std::string, Type>("^^^ret", S));
                for (Node a : x.NodeTypeOf.declarator.back().args) {
                    Check(a);
                }
            }

            MangleLValue(&x.Children[0]);
            Check(x.Children[0]);
            if (x.Children[0].NodeType == SCOPE_NODE && x.NodeTypeOf.declarator.size() > 0 && x.NodeTypeOf.declarator.back().TypeAttribute == FUNCTION) {
                scope.pop_back();
                return;
            }
            if (is_valid_cast(x.NodeTypeOf, x.Children[0].NodeTypeOf)) return;
            report_error(x.SourceToken, INVALID_TYPE, "Value cannot be explicitly or implicitly cast into requested destination Type shape");
            return;
        }
        if (x.NodeType == BINOP_NODE) {
            Check(x.Children[0]);
            Check(x.Children[1]);
            
            Type t0 = x.Children[0].NodeTypeOf;
            Type t1 = x.Children[1].NodeTypeOf;

            bool ptr0 = !t0.declarator.empty() && t0.declarator.back().TypeAttribute == POINTER;
            bool ptr1 = !t1.declarator.empty() && t1.declarator.back().TypeAttribute == POINTER;
            bool struct0 = t0.type >= 4 && t0.declarator.empty();
            bool struct1 = t1.type >= 4 && t1.declarator.empty();

            if (struct0 || struct1) {
                report_error(x.SourceToken, INVALID_OPERAND, "Binary operators cannot handle compound structures direct mapping");
                return;
            }

            if (ptr0 || ptr1) {
                if (x.SourceToken.name == PLUS) {
                    if (ptr0 && (t1.type == INT_T && t1.declarator.empty())) {
                        x.NodeTypeOf = t0;
                        return;
                    } else if (ptr1 && (t0.type == INT_T && t0.declarator.empty())) {
                        x.NodeTypeOf = t1;
                        return;
                    }
                } else if (x.SourceToken.name == MINUS) {
                    if (ptr0 && (t1.type == INT_T && t1.declarator.empty())) {
                        x.NodeTypeOf = t0;
                        return;
                    }
                    if (ptr0 && ptr1 && t0.type == t1.type) {
                        x.NodeTypeOf = Type(INT_T, {});
                        return;
                    }
                } else if (x.SourceToken.name == EE || x.SourceToken.name == NE || x.SourceToken.name == EEE || x.SourceToken.name == NEE) {
                    if (ptr0 && ptr1 && t0.type == t1.type) {
                        x.NodeTypeOf = Type(INT_T, {});
                        return;
                    }
                }
                report_error(x.SourceToken, INVALID_OPERAND, "Pointer operators must evaluation index offsets using raw whole integers");
                return;
            }

            if (x.SourceToken.name == UNION) {
                if (x.Children[0].NodeTypeOf.declarator.empty() || x.Children[1].NodeTypeOf.declarator.empty() || x.Children[0].NodeTypeOf.declarator.back().TypeAttribute != ARRAY || x.Children[1].NodeTypeOf.declarator.back().TypeAttribute != ARRAY)
                    report_error(x.SourceToken, INVALID_OPERAND, "Expected Array");
                else if ( x.Children[0].NodeTypeOf.declarator.back().size == 0 || x.Children[1].NodeTypeOf.declarator.back().size == 0) {
                    Type ret = Promote(t0, t1);
                    ret.declarator.back().size = 0;
                    x.Children[0] = {CAST_NODE, ret, x.Children[0].SourceToken, {x.Children[0]}};
                    x.Children[1] = {CAST_NODE, ret, x.Children[1].SourceToken, {x.Children[1]}};

                    Check(x.Children[0]);
                    Check(x.Children[1]);
                    x.NodeTypeOf = ret;
                    return;
                } else {
                    Type ret = Promote(t0, t1);
                    Type Aret = ret;
                    Aret.declarator.back().size = t0.declarator.back().size;
                    Type Bret = ret;
                    Bret.declarator.back().size = t1.declarator.back().size;
                    x.Children[0] = {CAST_NODE, Aret, x.Children[0].SourceToken, {x.Children[0]}};
                    x.Children[1] = {CAST_NODE, Bret, x.Children[1].SourceToken, {x.Children[1]}};
                    ret.declarator.back().size = Aret.declarator.back().size + Bret.declarator.back().size;
                    Check(x.Children[0]);
                    Check(x.Children[1]);
                    x.NodeTypeOf = ret;
                    return;
                }
            }
            Type ret = Promote(t0, t1);
            x.Children[0] = {CAST_NODE, ret, x.Children[0].SourceToken, {x.Children[0]}};
            x.Children[1] = {CAST_NODE, ret, x.Children[1].SourceToken, {x.Children[1]}};

            Check(x.Children[0]);
            Check(x.Children[1]);

            x.NodeTypeOf = ret;
            if (x.SourceToken.name != PLUS && x.SourceToken.name != MINUS && x.SourceToken.name != MUL && x.SourceToken.name != DIV) {
                x.NodeTypeOf = strip(x.NodeTypeOf);
                x.NodeTypeOf.type = INT_T;
            }
            if (x.SourceToken.name == EE || x.SourceToken.name == NE) {
                x.NodeTypeOf.declarator.clear();
            }
            return;
        }
    }

    Node OptimizeReferences(Node x) {
        for (size_t i = 0; i < x.Children.size(); ++i) {
            x.Children[i] = OptimizeReferences(x.Children[i]);
        }
        if (x.NodeType == DEREFER_NODE) {
            if (!x.Children.empty() && x.Children[0].NodeType == ADDR_NODE) {
                return x.Children[0].Children.empty() ? x : x.Children[0].Children[0]; 
            }
        }
        if (x.NodeType == ADDR_NODE) {
            if (!x.Children.empty() && x.Children[0].NodeType == DEREFER_NODE) {
                return x.Children[0].Children.empty() ? x : x.Children[0].Children[0];
            }
        }
        return x;
    }
};

struct Interpreter;
typedef struct Object {
    Type type;
    void *value;
    
    struct Object (*copy)(Interpreter *vm, const struct Object *self);
    void (*destructor)(Interpreter *vm, struct Object *self);
    Pos srcPos;
    struct Object (*arithmetic)(Interpreter *vm, const struct Object *A, const struct Object *B, Token *op_token);
    struct Object (*boolean)(Interpreter *vm, const struct Object *A, const struct Object *B, Token *op_token);
} Object;

struct OrderedMap {
    std::unordered_map<std::string, Object> map;
    std::vector<std::string> keys;

    void insert(const std::string& key, const Object& value) {
        map[key] = value;
        keys.push_back(key);
    }

    Object* find(const std::string& key) {
        auto it = map.find(key);
        return (it != map.end()) ? &it->second : nullptr;
    }
};

struct Interpreter {
    size_t Large;
    const char *filename;
    const char *code;
    unsigned char *cache;
    unsigned int cache_ptr = 0;
    size_t cache_size = 0;
    unsigned char *stack;
    unsigned int stack_ptr = 0;

    Interpreter(size_t largest_type_size, const char* file, const char* src) 
        : Large(largest_type_size), filename(file), code(src) {
        
        if (Large == 0) Large = 8; 
        
        cache_size = ((size_t)(Large * 102400));
        cache = new unsigned char[cache_size];
        stack = new unsigned char[1024 * 1024 * 2];
        printf("BEGIN\n");
    }
    std::vector<OrderedMap> scope = {{}};
    
    Node *debug_object = NULL;
    std::vector<Object> temps = {};

    int Breaker = 0;
    int Loop = 0;
    Object Returner = {{VOID_T, {}}};
    int Func = 0;
    std::vector<OrderedMap> scope_pool;
    std::vector<std::vector<Object>> temps_pool;
    size_t precache = 0;
    ~Interpreter() {
        delete[] stack;
        delete[] cache;
    }
    std::vector<T_aligner> T_array = {{0, 0}, {sizeof(long long), alignof(long long)}, {sizeof(double), alignof(double)},{sizeof(char), alignof(char)}};
    //this shoudl  before loops???
    Interpreter& operator =(Interpreter &other) {
    if(this != &other) {
        stack = other.stack;
        other.stack = nullptr;
        cache = other.cache;
        other.cache = nullptr;
        Large = other.Large;
        cache_size = other.cache_size;
        scope = other.scope;
        code = other.code;
        filename = other.filename;
        T_array = other.T_array; // <-- Add this line
    }
    return *this;
}
    size_t GetSizeOf(Type n) {
        return GetSizeOfRaw(n, T_array);
    }
    static size_t GetSizeOf(Type n, Interpreter *vm) {
        return GetSizeOfRaw(n, vm->T_array);
    }
    
    template <typename T>
    static Object SimpleCopy(Interpreter *vm, const Object *self) {
        memcpy(vm->cache + vm->cache_ptr, self->value, sizeof(T));
        vm->cache_ptr += sizeof(T);
        Object S = {self->type, vm->cache + vm->cache_ptr - sizeof(T)};
        S.srcPos = self->srcPos;
        InitializeObjectFunctionPointers(vm, &S);
        return S;
    }

    static Object ArrayCopy(Interpreter *vm, const Object *self) {
        Type Tcpy = self->type;
        Tcpy.declarator.pop_back();
        size_t elem_size = GetSizeOf(Tcpy, vm);

        std::vector<Object> elements;
        for (size_t i = 0; i < self->type.declarator.back().size; ++i) {
            Object elem;
            elem.type = Tcpy;
            elem.value = static_cast<unsigned char*>(self->value) + i * elem_size;
            elem.srcPos = self->srcPos;
            InitializeObjectFunctionPointers(vm, &elem);
            elements.push_back(elem);
        }
        std::vector<Object> copyvec;
        for (size_t i = 0; i < self->type.declarator.back().size; ++i) {
            Object copy = elements[i].copy(vm, &elements[i]);
            copyvec.push_back(copy);
        }
        Object S = {self->type, copyvec[0].value};
        S.srcPos = self->srcPos;
        InitializeObjectFunctionPointers(vm, &S);
        return S;
    }

    static Object DynamicArrayCopy(Interpreter *vm, const Object *self) {
        View view;
        memcpy(&view, self->value, sizeof(View));
        View ogView = view;
        void* new_array = new unsigned char[view.size];
        view.ptr = new_array;
        
        // Deep copy elements if they need copying
        Type Tcpy = self->type;
        Tcpy.declarator.pop_back();
        size_t elem_size = GetSizeOf(Tcpy, vm);
        size_t count = view.size / elem_size;

        for (size_t i = 0; i < count; ++i) {
            Object src_elem;
            src_elem.type = Tcpy;
            src_elem.value = static_cast<unsigned char*>(ogView.ptr) + i * elem_size;
            src_elem.srcPos = self->srcPos;
            InitializeObjectFunctionPointers(vm, &src_elem);
            
            Object copied_elem = src_elem.copy(vm, &src_elem);
            memcpy(static_cast<unsigned char*>(new_array) + i * elem_size, copied_elem.value, elem_size);
            
            // Clean up temporary copy from temps
            for (auto it = vm->temps.begin(); it != vm->temps.end(); ++it) {
                if (it->value == copied_elem.value) {
                    vm->temps.erase(it);
                    break;
                }
            }
        }
        memcpy(vm->cache + vm->cache_ptr, &view, sizeof(View));
        vm->cache_ptr += sizeof(View);
        Object S = {self->type, vm->cache + vm->cache_ptr - sizeof(View)};
        S.srcPos = self->srcPos;
        InitializeObjectFunctionPointers(vm, &S);
        return S;
    }

    // --- Array & Dynamic Array Destructors (Freeing Internal Contents) ---
    static void ArrayDestroy(Interpreter *vm, Object *self) {
        Type Tcpy = self->type;
        Tcpy.declarator.pop_back();
        size_t elem_size = GetSizeOf(Tcpy, vm);
        size_t ca = self->type.declarator.back().size;
        for (size_t i = 0; i < ca; ++i) {
            Object elem;
            elem.type = Tcpy;
            elem.value = static_cast<unsigned char*>(self->value) + i * elem_size;
            elem.srcPos = self->srcPos;
            InitializeObjectFunctionPointers(vm, &elem, 0);

            if (elem.destructor != nullptr) {
                elem.destructor(vm, &elem);
            }
        }
    }

    static void DynamicArrayDestroy(Interpreter *vm, Object *self) {
        View view;
        memcpy(&view, self->value, sizeof(View));
        
        if (view.ptr != nullptr && view.size > 0) {
            Type Tcpy = self->type;
            Tcpy.declarator.pop_back();
            size_t elem_size = GetSizeOf(Tcpy, vm);
            size_t count = view.size / elem_size;
            //printf("\n count %zu", count);;
            for (size_t i = 0; i < count; ++i) {
                Object elem;
                elem.type = Tcpy;
                elem.value = static_cast<unsigned char*>(view.ptr) + i * elem_size;
                elem.srcPos = self->srcPos;
                InitializeObjectFunctionPointers(vm, &elem, 0);
                if (elem.destructor != nullptr) {
                    elem.destructor(vm, &elem);
                }
            }
            delete[] (unsigned char *)view.ptr;
        }
    }

    static Object PointerOp(Interpreter *vm, const Object *A, const Object *B, Token *op_token) {
        void * Av;
        memcpy(&Av, A->value, sizeof(void *));

        void * Bv;
        memcpy(&Bv, B->value, sizeof(void *));

        long long unsigned Cv;
        
        if (op_token->name == EE || op_token->name == EEE) {
            Cv = Av == Bv;
        }
        else if (op_token->name == NE || op_token->name == NEE) {
            Cv = Av != Bv;
        } else {
            op_token->error = INVALID_OPERAND;
            Error(vm->filename, vm->code, *op_token);
        }

        uint8_t* destination_address = vm->cache + (vm->cache_ptr);
        vm->cache_ptr += sizeof(long long unsigned);
        memcpy(destination_address, &Cv, sizeof(long long unsigned));

        Object S;
        S.type = A->type;
        S.value = destination_address;
        S.srcPos = A->srcPos;
        InitializeObjectFunctionPointers(vm, &S);
        return S;
    }

    static Object ArrayOp(Interpreter *vm, const Object *A, const Object *B, Token *op_token) {
        Type Tcpy = A->type;
        Tcpy.declarator.pop_back();
        size_t elem_size = GetSizeOf(Tcpy, vm);
        
        if (op_token->name == UNION) {
            size_t sizeA = A->type.declarator.back().size;
            size_t sizeB = B->type.declarator.back().size;
            size_t total_size = sizeA + sizeB;

            size_t total_bytes = total_size * elem_size;
            uint8_t* dest = vm->cache + vm->cache_ptr;
            vm->cache_ptr += total_bytes;

            // Deep-copy elements from A using .copy
            for (size_t i = 0; i < sizeA; ++i) {
                Object elemA;
                elemA.type = Tcpy;
                elemA.value = static_cast<unsigned char*>(A->value) + i * elem_size;
                elemA.srcPos = A->srcPos;
                InitializeObjectFunctionPointers(vm, &elemA);

                Object copied = elemA.copy(vm, &elemA);
                memcpy(dest + i * elem_size, copied.value, elem_size);

                for (auto it = vm->temps.begin(); it != vm->temps.end(); ++it) {
                    if (it->value == copied.value) {
                        vm->temps.erase(it);
                        break;
                    }
                }
            }
            // Deep-copy elements from B using .copy
            for (size_t i = 0; i < sizeB; ++i) {
                Object elemB;
                elemB.type = Tcpy;
                elemB.value = static_cast<unsigned char*>(B->value) + i * elem_size;
                elemB.srcPos = B->srcPos;
                InitializeObjectFunctionPointers(vm, &elemB);

                Object copied = elemB.copy(vm, &elemB);
                memcpy(dest + (sizeA + i) * elem_size, copied.value, elem_size);

                for (auto it = vm->temps.begin(); it != vm->temps.end(); ++it) {
                    if (it->value == copied.value) {
                        vm->temps.erase(it);
                        break;
                    }
                }
            }

            Type res_type = A->type;
            res_type.declarator.back().size = total_size;

            Object S = {res_type, dest};
            S.srcPos = A->srcPos;
            InitializeObjectFunctionPointers(vm, &S);
            return S;
        }
        std::vector<Object> elements;
        for (size_t i = 0; i < A->type.declarator.back().size; ++i) {
            Object elemA;
            elemA.type = Tcpy;
            elemA.value = static_cast<unsigned char*>(A->value) + i * elem_size;
            elemA.srcPos = A->srcPos;
            InitializeObjectFunctionPointers(vm, &elemA);

            Object elemB;
            elemB.type = Tcpy;
            elemB.value = static_cast<unsigned char*>(B->value) + i * elem_size;
            elemB.srcPos = B->srcPos;
            InitializeObjectFunctionPointers(vm, &elemB);
            elements.push_back(elemA.arithmetic(vm, &elemA, &elemB, op_token));
        }
        std::vector<Object> copyvec;
        for (size_t i = 0; i < A->type.declarator.back().size; ++i) {
            Object copy = elements[i].copy(vm, &elements[i]);
            copyvec.push_back(copy);
        }
        if (op_token->name == EE || op_token->name == NE) {
            bool result = true;

            for (const Object &obj : copyvec) {
                long long v;
                memcpy(&v, obj.value, sizeof(long long));

                if (!v) {
                    result = false;
                    break;
                }
            }

            if (op_token->name == NE)
                result = !result;

            long long out = result;

            memcpy(vm->cache + vm->cache_ptr, &out, sizeof(long long));

            Object S;
            S.type = {INT_T, {}};
            S.value = vm->cache + vm->cache_ptr;
            S.srcPos = A->srcPos;

            vm->cache_ptr += sizeof(long long);

            InitializeObjectFunctionPointers(vm, &S);
            return S;
        }
        Object S = {A->type, copyvec[0].value};
        S.srcPos = A->srcPos;
        InitializeObjectFunctionPointers(vm, &S);
        return S;
    }

    static Object DynamicArrayOp(Interpreter *vm, const Object *A, const Object *B, Token *op_token) {
        Type Tcpy = A->type;
        Tcpy.declarator.pop_back();
        size_t elem_size = GetSizeOf(Tcpy, vm);
        
        std::vector<Object> elements;
        View viewA;
        memcpy(&viewA, A->value, sizeof(View));
        View viewB;
        memcpy(&viewB, B->value, sizeof(View));
        if (op_token->name == UNION) {
            size_t countA = 0, countB = 0;
            void *ptrA = nullptr, *ptrB = nullptr;

            auto get_array_info = [&](const Object& obj, size_t& out_count, void*& out_ptr) {
                Type t = obj.type;
                bool is_dynamic = (!t.declarator.empty() && t.declarator.back().TypeAttribute == ARRAY && t.declarator.back().size == 0);
                if (is_dynamic) {
                    View view;
                    memcpy(&view, obj.value, sizeof(View));
                    out_ptr = view.ptr;
                    out_count = view.size / elem_size;
                } else {
                    out_count = t.declarator.back().size;
                    out_ptr = obj.value;
                }
            };

            get_array_info(*A, countA, ptrA);
            get_array_info(*B, countB, ptrB);

            size_t total_count = countA + countB;
            size_t total_bytes = total_count * elem_size;

            View finalView;
            finalView.size = total_bytes;
            finalView.ptr = new unsigned char[total_bytes];

            // Deep-copy elements from A using .copy
            for (size_t i = 0; i < countA; ++i) {
                Object elemA;
                elemA.type = Tcpy;
                elemA.value = static_cast<unsigned char*>(ptrA) + i * elem_size;
                elemA.srcPos = A->srcPos;
                InitializeObjectFunctionPointers(vm, &elemA);

                Object copied = elemA.copy(vm, &elemA);
                memcpy(static_cast<unsigned char*>(finalView.ptr) + i * elem_size, copied.value, elem_size);

                for (auto it = vm->temps.begin(); it != vm->temps.end(); ++it) {
                    if (it->value == copied.value) {
                        vm->temps.erase(it);
                        break;
                    }
                }
            }

            // Deep-copy elements from B using .copy
            for (size_t i = 0; i < countB; ++i) {
                Object elemB;
                elemB.type = Tcpy;
                elemB.value = static_cast<unsigned char*>(ptrB) + i * elem_size;
                elemB.srcPos = B->srcPos;
                InitializeObjectFunctionPointers(vm, &elemB);

                Object copied = elemB.copy(vm, &elemB);
                memcpy(static_cast<unsigned char*>(finalView.ptr) + (countA + i) * elem_size, copied.value, elem_size);

                for (auto it = vm->temps.begin(); it != vm->temps.end(); ++it) {
                    if (it->value == copied.value) {
                        vm->temps.erase(it);
                        break;
                    }
                }
            }

            memcpy(vm->cache + vm->cache_ptr, &finalView, sizeof(View));
            vm->cache_ptr += sizeof(View);
            
            Object S = {A->type, vm->cache + vm->cache_ptr - sizeof(View)};
            S.srcPos = A->srcPos;
            InitializeObjectFunctionPointers(vm, &S);
            return S;
        }
        for (size_t i = 0; i < viewA.size/elem_size; ++i) {
            Object elemA;
            elemA.type = Tcpy;
            elemA.value = static_cast<unsigned char*>(viewA.ptr) + i * elem_size;
            elemA.srcPos = A->srcPos;
            InitializeObjectFunctionPointers(vm, &elemA);

            Object elemB;
            elemB.type = Tcpy;
            elemB.value = static_cast<unsigned char*>(viewB.ptr) + i * elem_size;
            InitializeObjectFunctionPointers(vm, &elemB);
            elemB.srcPos = B->srcPos;
            elements.push_back(elemA.arithmetic(vm, &elemA, &elemB, op_token));
        }
        if (op_token->name == EE || op_token->name == NE) {
            bool result = true;

            for (Object &obj : elements) {
                long long v;
                memcpy(&v, obj.value, sizeof(long long));

                if (!v) {
                    result = false;
                    break;
                }
            }

            if (op_token->name == NE)
                result = !result;

            long long out = result;

            memcpy(vm->cache + vm->cache_ptr, &out, sizeof(long long));

            Object S;
            S.type = {INT_T, {}};
            S.value = vm->cache + vm->cache_ptr;
            S.srcPos = A->srcPos;

            vm->cache_ptr += sizeof(long long);

            InitializeObjectFunctionPointers(vm, &S);
            return S;
        }
        View finalView;
        finalView.size = viewA.size;
        finalView.ptr = new unsigned char[viewA.size];
        size_t i = 0;
        for (Object &a: elements) {
            memcpy((unsigned char*)(finalView.ptr) + i * elem_size, a.value, elem_size);
            i++;
        }
        memcpy(vm->cache + vm->cache_ptr, &finalView, sizeof(View));
        vm->cache_ptr += sizeof(View);

        Object S = {A->type, vm->cache + vm->cache_ptr - sizeof(View)};
        S.srcPos = A->srcPos;
        InitializeObjectFunctionPointers(vm, &S);
        return S;
    }

    template <typename T>
    static Object SimpleOp(Interpreter *vm, const struct Object *A, const struct Object *B, Token *op_token) {
        T Av;
        memcpy(&Av, A->value, sizeof(T));

        T Bv;
        memcpy(&Bv, B->value, sizeof(T));
        uint8_t* destination_address;
        
        Object S;
        S.type = A->type;
        if (op_token->name == EE || op_token->name == EEE || op_token->name == NE || op_token->name == NEE || op_token->name == GT || op_token->name == GE || op_token->name == LT || op_token->name == LE || op_token->name == AND || op_token->name == OR || op_token->name == NOT) {
            long long unsigned int Cv;
            if (op_token->name == EE || op_token->name == EEE) {
                Cv = Av == Bv;
            }
            if (op_token->name == NE || op_token->name == NEE) {
                Cv = Av != Bv;
            }
            if (op_token->name == GT) {
                Cv = Av > Bv;
            }
            if (op_token->name == LT) {
                Cv = Av < Bv;
            }
            if (op_token->name == LE) {
                Cv = Av <= Bv;
            }
            if (op_token->name == GE) {
                Cv = Av >= Bv;
            }
            if (op_token->name == AND) {
                Cv = Av && Bv;
            }
            if (op_token->name == OR) {
                Cv = Av || Bv;
            }
            if (op_token->name == NOT) {
                Cv = !(Bv);
            }
            destination_address = vm->cache + (vm->cache_ptr);
            vm->cache_ptr += sizeof(long long);
            memcpy(destination_address, &Cv, sizeof(long long));

            S.type = strip(S.type);
        } else {
            T Cv;
            if (op_token->name == PLUS) {
                Cv = Av + Bv;
            }
            if (op_token->name == MINUS) {
                Cv = Av - Bv;
            }
            if (op_token->name == MUL) {
                Cv = Av * Bv;
            }
            if (op_token->name == DIV) {
                if (Bv == 0) {
                    op_token->error = DIVISION_BY_ZERO;
                    Error(vm->filename, vm->code, *op_token);
                }
                Cv = Av / Bv;
            }

            destination_address = vm->cache + (vm->cache_ptr);
            vm->cache_ptr += sizeof(T);
            memcpy(destination_address, &Cv, sizeof(T));
        }

        S.value = destination_address;
        S.srcPos = A->srcPos;
        InitializeObjectFunctionPointers(vm, &S);
        return S;
    }

    template <typename T>
    static Object ShallowCopy(Interpreter *vm, const Object *self) {
        return *self;
    }

    static Object StructCopy(Interpreter *vm, const Object *self) {
        std::vector<Object> saved_temps = std::move(vm->temps);
        vm->temps.clear();

        size_t total = vm->T_array[self->type.type].n;
        unsigned char *dest = vm->cache + vm->cache_ptr;
        vm->cache_ptr += total;
        memset(dest, 0, total);

        for (std::string &key: vm->T_array[self->type.type].positions.keys) {
            TypePos field = vm->T_array[self->type.type].positions.map[key];
            Object mini = {field.T, (char *)self->value + field.x};
            mini.srcPos = self->srcPos;
            InitializeObjectFunctionPointers(vm, &mini);

            Object copied = mini.copy(vm, &mini);
            memcpy(dest + field.x, copied.value, GetSizeOfRaw(field.T, vm->T_array));
        }

        vm->temps = std::move(saved_temps);

        Object self2 = {self->type, dest};
        self2.srcPos = self->srcPos;
        InitializeObjectFunctionPointers(vm, &self2);
        return self2;
    }

    void static StructDestroy(Interpreter *vm, Object *self) {
        std::vector<Object> saved_temps = std::move(vm->temps);
        vm->temps.clear();

        for (std::string &x: vm->T_array[self->type.type].positions.keys) {
            Object mini = {vm->T_array[self->type.type].positions.map[x].T, (char *)self->value + vm->T_array[self->type.type].positions.map[x].x};
            mini.srcPos = self->srcPos;
            InitializeObjectFunctionPointers(vm, &mini,0);
            if (mini.destructor)
                mini.destructor(vm, &mini);
        }

        vm->temps.clear();
        vm->temps = std::move(saved_temps);
        return;
    }
    void static Zeroinit(Interpreter *vm, Object *self) {
        
        if (self->destructor == DynamicArrayDestroy) {
            View view = {0, NULL};
            memcpy(self->value, &view, sizeof(view));
        }
        if (self->destructor == StructDestroy) {
            for (std::string &x: vm->T_array[self->type.type].positions.keys) {
                Object mini = {vm->T_array[self->type.type].positions.map[x].T, (char *)self->value + vm->T_array[self->type.type].positions.map[x].x};
                mini.srcPos = self->srcPos;
                InitializeObjectFunctionPointers(vm, &mini);
                Zeroinit(vm, &mini);
            }

        }
    }

    static void InitializeObjectFunctionPointers(Interpreter *vm, Object *object, int Register = 1) {
        if (object->type.type == INT_T && object->type.declarator.empty()) {
            object->copy = Interpreter::SimpleCopy<long long int>;
            object->destructor = NULL;
            object->arithmetic = Interpreter::SimpleOp<long long int>;
        }
        else if (object->type.type == FLOAT_T && object->type.declarator.empty()) {
            object->copy = Interpreter::SimpleCopy<double>;
            object->destructor = NULL;
            object->arithmetic = Interpreter::SimpleOp<double>;
        }
        else if (object->type.type == CHAR_T && object->type.declarator.empty()) {
            object->copy = Interpreter::SimpleCopy<char>;
            object->destructor = NULL;
            object->arithmetic = Interpreter::SimpleOp<char>;
        }
        else if (object->type.type >= 4 && object->type.declarator.empty()) {
            object->copy = Interpreter::StructCopy;
            object->destructor = Interpreter::StructDestroy;
            object->arithmetic = NULL;
        }
        else if (object->type.declarator.size() > 0 && object->type.declarator.back().TypeAttribute == ARRAY && object->type.declarator.back().size > 0) {
            object->copy = Interpreter::ArrayCopy;
            object->destructor = Interpreter::ArrayDestroy; // Fixed: now calls ArrayDestroy to free internal contents
            object->arithmetic = Interpreter::ArrayOp; 
        }
        else if (object->type.declarator.size() > 0 && object->type.declarator.back().TypeAttribute == ARRAY && object->type.declarator.back().size == 0) {
            object->copy = Interpreter::DynamicArrayCopy;
            object->destructor = Interpreter::DynamicArrayDestroy; // Fixed: now destroys contents & frees buffer
            object->arithmetic = Interpreter::DynamicArrayOp; 
        }
        else if (object->type.declarator.size() > 0 && object->type.declarator.back().TypeAttribute == POINTER) {
            object->copy = Interpreter::SimpleCopy<void *>;
            object->destructor = NULL;
            object->arithmetic = Interpreter::PointerOp;
        }
        else if (object->type.declarator.size() > 0 && object->type.declarator.back().TypeAttribute == FUNCTION) {
            object->copy = Interpreter::SimpleCopy<Node *>;
            object->destructor = NULL;
            object->arithmetic = NULL;
        }

        uint8_t* cache_start = static_cast<uint8_t*>(vm->cache);
        uint8_t* cache_end   = cache_start + vm->cache_size;
        uint8_t* obj_ptr     = static_cast<uint8_t*>(object->value);

        if (object->destructor != nullptr &&
    obj_ptr >= cache_start &&
    obj_ptr < cache_end &&
    Register) {
    vm->temps.push_back(*object);
}
    }

    Object Evaluate(Node& x) {
        if (x.NodeType == BREAK_NODE) {
            Breaker = 1;
            if (!Loop) {
                x.SourceToken.error = NOT_IN_LOOP;
                Error(filename, code, x.SourceToken);
            }
        }
        if (x.NodeType == CONTINUE_NODE) {
            Breaker = 2;
            if (!Loop) {
                x.SourceToken.error = NOT_IN_LOOP;
                Error(filename, code, x.SourceToken);
            }
        }
        if (Breaker || Returner.type.type != VOID_T) {
            return {{VOID_T, {}}, cache};
        }
        
        if (x.NodeType == SIZE_NODE) {
            Object r = Evaluate(x.Children[0]);
            long long val;
            if (r.type.declarator.back().size == 0) {
                View b;
                memcpy(&b, r.value, sizeof(b));
                Type miniR = r.type;
                miniR.declarator.pop_back();
                val = b.size/GetSizeOf(miniR);
                
            } else {
                val = r.type.declarator.back().size;
            }
            Object obj;
            obj.type = x.NodeTypeOf;
            
            memcpy(cache + cache_ptr, &val, sizeof(long long));
            obj.value = cache + cache_ptr;
            cache_ptr += sizeof(long long);
            obj.srcPos = x.SourceToken.pos;
        
            InitializeObjectFunctionPointers(this, &obj);
            return obj;
        }
        if (x.NodeType == STOP_CONTINUE) {
            Breaker = 0;
            return {{VOID_T, {}}, cache};
        }
        
        if (x.NodeType == STRUCT_NODE) return Object{x.NodeTypeOf, NULL};
        if (x.NodeType == RETURN_NODE) {
    if (!Func) {
        x.SourceToken.error = NOT_IN_FUNC;
        Error(filename, code, x.SourceToken);
    }

    Object* ret_obj = nullptr;
    for (auto it = scope.rbegin(); it != scope.rend(); ++it) {
        auto found = it->map.find("^^^ret");
        if (found != it->map.end()) {
            ret_obj = &found->second;
            break;
        }
    }

    if (ret_obj == nullptr) {
        // Handle missing return slot.
        return {{VOID_T, {}}, cache};
    }

    if (x.Children.size() == 1) {
        Returner = Evaluate(x.Children[0]);
        InitializeObjectFunctionPointers(this, &Returner);

        for (auto it = temps.begin(); it != temps.end(); ++it) {
            if (it->value == Returner.value) {
                temps.erase(it);
                break;
            }
        }

        Object copied_return = ret_obj->copy(this, &Returner);

        memcpy(
            ret_obj->value,
            copied_return.value,
            GetSizeOf(ret_obj->type)
        );

        for (auto it = temps.begin(); it != temps.end(); ++it) {
            if (it->value == copied_return.value) {
                temps.erase(it);
                break;
            }
        }
    }
    else {
        Returner = {{INT_T, {}}};
    }

    return {{VOID_T, {}}, cache};
}
        if (x.NodeType == C_INTERUPT_NODE) {
            Cfn(this);
            return Object{};
        }
        if (x.NodeType == SCOPE_NODE) {

    std::vector<Object> TCPY;
    TCPY.swap(temps);

    if (!temps_pool.empty()) {
        temps.swap(temps_pool.back());
        temps_pool.pop_back();
    }

    if (!scope_pool.empty()) {
        scope.push_back(std::move(scope_pool.back()));
        scope_pool.pop_back();
    }
    else {
        scope.emplace_back();
    }

    size_t SP = stack_ptr;
    size_t CP = cache_ptr;

    Object result;

    for (Node& n : x.Children) {

        for (Object& obj : temps) {
            if (obj.destructor != nullptr) {
                Object copy = obj;
                copy.destructor(this, &copy);
            }
        }

        temps.clear();
        cache_ptr = CP;

        result = Evaluate(n);
    }

    for (Object& obj : temps) {
        if (obj.destructor != nullptr) {
            obj.destructor(this, &obj);
        }
    }

    temps.clear();
    temps_pool.emplace_back();
    temps_pool.back().swap(temps);

    temps.swap(TCPY);
    OrderedMap& current_scope = scope.back();

    for (auto it = current_scope.keys.rbegin();
         it != current_scope.keys.rend(); ++it) {

        auto found = current_scope.map.find(*it);

        if (found != current_scope.map.end()) {
            Object value = found->second;

            if (value.destructor != nullptr) {
                value.destructor(this, &value);
            }
        }
    }

    OrderedMap finished_scope = std::move(scope.back());
    scope.pop_back();

    finished_scope.map.clear();
    finished_scope.keys.clear();

    scope_pool.push_back(std::move(finished_scope));

    stack_ptr = SP;

    return result;
}
        if (x.NodeType == STRUCT_ACCESS_NODE) {
            Object L = Evaluate(x.Children[0]);
            Object newobj = {
                T_array[x.Children[0].NodeTypeOf.type].positions.map[
                    T_array[x.Children[0].NodeTypeOf.type].positions.keys[std::get<long long int>(x.SourceToken.value)]].T,
                (char *)L.value + T_array[x.Children[0].NodeTypeOf.type].positions.map[
                    T_array[x.Children[0].NodeTypeOf.type].positions.keys[std::get<long long int>(x.SourceToken.value)]].x };

            newobj.srcPos = x.SourceToken.pos;
            InitializeObjectFunctionPointers(this, &newobj, 0);
            return newobj;
        }
        if (x.NodeType == NUMBER_NODE) {
            Object obj;
            obj.type = x.NodeTypeOf;
            if (std::holds_alternative<long long>(x.SourceToken.value)) {
                long long val = std::get<long long>(x.SourceToken.value);
                memcpy(cache + cache_ptr, &val, sizeof(long long));
                obj.value = cache + cache_ptr;
                cache_ptr += sizeof(long long);
            } else if (std::holds_alternative<double>(x.SourceToken.value)) {
                double val = std::get<double>(x.SourceToken.value);
                memcpy(cache + cache_ptr, &val, sizeof(double));
                obj.value = cache + cache_ptr;
                cache_ptr += sizeof(double);
            }
            obj.srcPos = x.SourceToken.pos;
            InitializeObjectFunctionPointers(this, &obj);
            return obj;
        }
        if (x.NodeType == IF_NODE) {
            Object left = Evaluate(x.Children[0]);
            long long unsigned int truthy = 0;
            memcpy(&truthy, left.value, sizeof(truthy));
            if (truthy) {
                return Evaluate(x.Children[1]);
            } else if (x.Children.size() > 2) {
                return Evaluate(x.Children[2]);
            }
            return left;
        }
        if (x.NodeType == WHILE_NODE) {
            int pcptr = cache_ptr;
            Object left = Evaluate(x.Children[0]);
            long long unsigned int truthy;
            memcpy(&truthy, left.value, sizeof(truthy));
            while (truthy) {
                cache_ptr = pcptr;
                int Preloop = Loop;
                Loop = 1;
                Evaluate(x.Children[1]);
                Loop = Preloop;
                if (Breaker == 1) {
                    Breaker = 0;
                    break;
                }
                Breaker = 0;
                if (Returner.type.type != VOID_T) break;
                Object left = Evaluate(x.Children[0]);
                memcpy(&truthy, left.value, sizeof(truthy));
            }
            return left;
        }if (x.NodeType == CALL_NODE) {
            size_t saved_stack_ptr = stack_ptr; 

            Object V = Evaluate(x.Children[0]);
            scope.push_back(OrderedMap());
            
            scope.back().insert("^^^ret", Object{x.NodeTypeOf, stack + stack_ptr});
            stack_ptr += GetSizeOf(x.NodeTypeOf);
            InitializeObjectFunctionPointers(this, &scope.back().map["^^^ret"]);
            
            int Prefunc = Func;
            void *val = cache + cache_ptr;
            precache = cache_ptr;
            
            std::vector<Object> OBJVAL;
            const auto& func_args = x.Children[0].NodeTypeOf.declarator.back().args;

            for (size_t y = 1; y < x.Children.size(); y++) {
                const Node& param_node = func_args[y - 1];
                Object r = Evaluate(x.Children[y]);
                
                Object l;
                l.type = param_node.NodeTypeOf;
                l.value = stack + stack_ptr;
                stack_ptr += GetSizeOf(l.type);
                l.srcPos = param_node.SourceToken.pos;
                InitializeObjectFunctionPointers(this, &l);

                // Bind parameter name to its stack slot in the function scope
                std::string param_name = std::get<std::string>(param_node.SourceToken.value);
                scope.back().insert(param_name, l);

                // Copy argument value into parameter stack slot
                memcpy(l.value, r.value, GetSizeOf(l.type));
                OBJVAL.push_back(l);
            }

            Func = 1;
            Object retval;
           retval.srcPos = x.SourceToken.pos;
           /*for (auto& u: OBJVAL) {
                    
                    printf("INPUT... %.*s: ", V.srcPos.size, V.srcPos.Code.c_str()+V.srcPos.start);
                    for (size_t i = 0; i < GetSizeOf(u.type); i++) {
                        printf("%hhu ", ((char *)(u.value))[i]);
                    }
                    printf("\n");
                }*/
            if ((*(Node **)V.value)->NodeType == C_CALL_NODE) {
                Object (**fb)(Interpreter *vm, Object *x, size_t n) = (Object (**)(Interpreter *vm, Object *x, size_t n)) std::get<void *>((*(Node **)V.value)->SourceToken.value);
                
                retval = (*fb)(this, OBJVAL.data(), OBJVAL.size());
            } else {
                Evaluate(**(Node **)V.value);
                retval = scope.back().map["^^^ret"];
            }
            Func = Prefunc;
        
            scope.pop_back();
            stack_ptr = saved_stack_ptr;
            
            Object new_obj = {retval.type, cache + cache_ptr};
            new_obj.srcPos = retval.srcPos;
            if (x.NodeTypeOf.type != VOID_T && x.NodeTypeOf.declarator.empty()) {
                InitializeObjectFunctionPointers(this, &new_obj);
            }
            memcpy(new_obj.value, retval.value, GetSizeOf(retval.type));
            Returner.type.type = VOID_T;
            cache_ptr += GetSizeOf(retval.type);
            
                    /*printf("OUTPUT... %.*s: ", new_obj.srcPos.size, new_obj.srcPos.Code.c_str()+new_obj.srcPos.start);
                    for (size_t i = 0; i < GetSizeOf(new_obj.type); i++) {
                        printf("%hhu ", ((char *)(new_obj.value))[i]);
                    }
                    printf("\n");*/
            return new_obj;
        }
        if (x.NodeType == ADDR_NODE) {
            Object unit = Evaluate(x.Children[0]);
            void *val = unit.value;
            memcpy(cache + cache_ptr, &val, sizeof(void *));

            Object S = {x.NodeTypeOf, cache + cache_ptr};
            S.srcPos = x.SourceToken.pos;

            InitializeObjectFunctionPointers(this, &S);
            cache_ptr += sizeof(void *);
            return S;
        }
        if (x.NodeType == DEREFER_NODE) {
            Object unit = Evaluate(x.Children[0]);
            void *value;
            memcpy(&value, unit.value, sizeof(void *));
            Object S = {x.NodeTypeOf, value};
            S.srcPos = unit.srcPos;
            InitializeObjectFunctionPointers(this, &S);
            return S;
        }
        //please look here, there is a bug which overwrites the cache or something.
        if (x.NodeType == INDEX_NODE) {
            Object array = Evaluate(x.Children[0]);
            Object index = Evaluate(x.Children[1]);
            
            long long idx;
            memcpy(&idx, index.value, sizeof(long long));
            Type T = array.type;
            if (array.type.declarator.back().size == 0) {
                T.declarator.pop_back();
                size_t elem_size = GetSizeOf(T);

                View view;
                memcpy(&view, array.value, sizeof(View));
                if (idx * GetSizeOf(T) >= view.size) {
                    x.SourceToken.error = INDEX_OUT_OF_RANGE;
                    Error(filename, code, x.SourceToken);
                    return {Type{VOID_T, {}}, nullptr};
                }
                Object newObj = {T, static_cast<uint8_t*>(view.ptr) + idx * GetSizeOf(T)};
                newObj.srcPos = x.SourceToken.pos;
                InitializeObjectFunctionPointers(this, &newObj);
                return newObj;
            }
            T.declarator.pop_back();
            if (idx < 0 || idx >= array.type.declarator.back().size) {
                x.SourceToken.error = INDEX_OUT_OF_RANGE;
                Error(filename, code, x.SourceToken);
                return {Type{VOID_T, {}}, nullptr};
            }
            Object newObj = {T, static_cast<uint8_t*>(array.value) + idx * GetSizeOf(T)};
            newObj.srcPos = x.SourceToken.pos;
            InitializeObjectFunctionPointers(this, &newObj);
            return newObj;
        }if (x.NodeType == ARRAY_NODE) {
            Object obj;
            obj.type = x.NodeTypeOf;

            Type element_type = x.NodeTypeOf;
            if (!element_type.declarator.empty()) {
                element_type.declarator.pop_back();
            }
            size_t elem_size = GetSizeOf(element_type);
            size_t count = x.Children.size();

            size_t start_cache_ptr = cache_ptr;
            cache_ptr += count * elem_size;

            for (size_t i = 0; i < count; ++i) {
                Object slot;
                slot.type = element_type;
                slot.value = cache + start_cache_ptr + i * elem_size;
                slot.srcPos = x.Children[i].SourceToken.pos;
                InitializeObjectFunctionPointers(this, &slot, 0);
                Zeroinit(this, &slot);

                Object rvalue = Evaluate(x.Children[i]);
                if (rvalue.value == nullptr) {
                    return {Type{VOID_T, {}}, nullptr};
                }

                for (size_t t = 0; t < temps.size(); ++t) {
                    if (temps[t].value == rvalue.value) {
                        temps.erase(temps.begin() + t);
                        --t;
                    }
                }

                Object copied_rvalue = rvalue.copy(this, &rvalue);
                if (slot.destructor != nullptr) {
                    slot.destructor(this, &slot);
                }
                memcpy(slot.value, copied_rvalue.value, elem_size);

                for (auto it = temps.begin(); it != temps.end(); ++it) {
                    if (it->value == copied_rvalue.value) {
                        temps.erase(it);
                        break;
                    }
                }
            }

            obj.value = cache + start_cache_ptr;
            obj.srcPos = x.SourceToken.pos;
            InitializeObjectFunctionPointers(this, &obj);
            return obj;
        }
        if (x.NodeType == DECL_NODE) {
            Object obj;
            obj.type = x.NodeTypeOf;
            obj.value = stack + stack_ptr;
            stack_ptr += GetSizeOf(obj.type);
            obj.srcPos = x.SourceToken.pos;
            InitializeObjectFunctionPointers(this, &obj);
            Zeroinit(this, &obj);
            scope[scope.size()-1].insert(std::get<std::string>(x.SourceToken.value), obj);
            return obj;
        }
            if (x.NodeType == ACCESS_NODE) {
    const std::string& name = std::get<std::string>(x.SourceToken.value);

    if (!scope.empty()) {
        // Most common case: variable is in the current scope.
        if (Object* obj = scope.back().find(name)) {
            return *obj;
        }

        // Search parent scopes only if necessary.
        for (size_t i = scope.size() - 1; i > 0; --i) {
            if (Object* obj = scope[i - 1].find(name)) {
                return *obj;
            }
        }
    }

    x.SourceToken.error = UNDECLARED_VARIABLE;
    Error(filename, code, x.SourceToken);
    return {Type{VOID_T, {}}, nullptr};
}
        if (x.NodeType == ASSIGN_NODE) {
            Object lvalue = Evaluate(x.Children[0]);
            Object rvalue = Evaluate(x.Children[1]);
            for (int i = 0; i < temps.size(); i++) {
                if (temps[i].value == rvalue.value) {
                    temps.erase(temps.begin() + i);
                }
            }
            Object copied_rvalue = rvalue.copy(this, &rvalue);
            if (lvalue.destructor != nullptr) {
                lvalue.destructor(this, &lvalue);
            }
            memcpy(lvalue.value, copied_rvalue.value, GetSizeOf(lvalue.type));
            for (auto it = temps.begin(); it != temps.end(); ++it) {
                if (it->value == copied_rvalue.value) {
                    temps.erase(it);
                    break;
                }
            }
            if (rvalue.type.declarator.back().TypeAttribute == ARRAY && rvalue.type.declarator.back().size == 0) {
                View view;
                memcpy(&view, rvalue.value, sizeof(view));
                
            }
            return lvalue;
        }
        if (x.NodeType == NODE_BUNDLE) {
            Object result;
            for (Node &n: x.Children) {
                result = Evaluate(n);
            }
            return result;

        }
        if (x.NodeType == GLOBAL_NODE_ARRAY) {
            Object result;
            size_t CP = cache_ptr;
            std::vector<Object> TCPY;
            TCPY.swap(temps);
            for (Node &n: x.Children) {
                for (Object obj: temps) {
                    if (obj.destructor != NULL) {
                        obj.destructor(this, &obj);
                    }
                }
                temps.clear();
                cache_ptr = 0;
                result = Evaluate(n);
             }
            
            for (Object &obj: temps) {
                if (obj.destructor != NULL) {
                    obj.destructor(this, &obj);
                }
            }
            temps.swap(TCPY);
            return result;
        }
        
        if (x.NodeType == CAST_NODE) {

            // =====================================================
            // STRUCT / AGGREGATE INITIALIZATION
            // =====================================================

            if (
                x.Children[0].NodeType == ARRAY_NODE &&
                (x.Children[0].NodeTypeOf.type >= 4 ||
                 x.Children[0].NodeTypeOf.declarator.empty())
            ) {
                size_t fake_cache_ptr = cache_ptr;
                cache_ptr += T_array[x.NodeTypeOf.type].n;

                size_t i = 0;

                for (Node &n : x.Children[0].Children) {
                    Type field_type =
                        T_array[x.NodeTypeOf.type]
                        .positions.map[
                            T_array[x.NodeTypeOf.type].positions.keys[i]
                        ].T;

                    size_t field_offset =
                        T_array[x.NodeTypeOf.type]
                        .positions.map[
                            T_array[x.NodeTypeOf.type].positions.keys[i]
                        ].x;

                    Object elem = Evaluate(n);

                    size_t bytes_to_copy =
                        (!field_type.declarator.empty() &&
                         field_type.declarator.back().TypeAttribute == ARRAY &&
                         field_type.declarator.back().size == 0)
                        ? sizeof(View)
                        : GetSizeOf(field_type);

                    memcpy(
                        cache + fake_cache_ptr + field_offset,
                        elem.value,
                        bytes_to_copy
                    );

                    i++;

                    // Transfer ownership from temporary storage.
                    if (elem.destructor != nullptr) {
                        for (auto it = temps.begin(); it != temps.end(); ++it) {
                            if (it->value == elem.value) {
                                temps.erase(it);
                                break;
                            }
                        }
                    }
                }

                Object S = Object{
                    x.NodeTypeOf,
                    cache + fake_cache_ptr
                };

                cache_ptr = fake_cache_ptr + T_array[x.NodeTypeOf.type].n;

                S.srcPos = x.SourceToken.pos;
                InitializeObjectFunctionPointers(this, &S);

                return S;
            }


            // =====================================================
            // FUNCTION POINTER CASTING
            // =====================================================

            if (
                x.Children[0].NodeType == SCOPE_NODE &&
                x.NodeTypeOf.declarator.size() > 0 &&
                x.NodeTypeOf.declarator.back().TypeAttribute == FUNCTION
            ) {
                int Prefunc = Func;
                Func = 1;

                Object obj = {
                    x.NodeTypeOf,
                    cache + cache_ptr
                };

                void *p = (void *)&x.Children[0];

                memcpy(obj.value, &p, sizeof(Node *));

                cache_ptr += sizeof(Node *);

                obj.srcPos = x.SourceToken.pos;

                InitializeObjectFunctionPointers(this, &obj);

                Func = Prefunc;

                debug_object = (Node *)obj.value;

                return obj;
            }


            // =====================================================
            // EVALUATE SOURCE
            // =====================================================

            Object src = Evaluate(x.Children[0]);

            if (src.value == nullptr) {
                x.SourceToken.error = UNDEFINED_VARIABLE;
                Error(filename, code, x.SourceToken);
                return src;
            }
            if (x.NodeTypeOf.type >= 4 && x.NodeTypeOf.declarator.empty()) {
                return src.copy(this, &src);
            }
            Object dest;
            dest.type = x.NodeTypeOf;

            bool dest_is_dynamic =
                (!dest.type.declarator.empty() &&
                 dest.type.declarator.back().TypeAttribute == ARRAY &&
                 dest.type.declarator.back().size == 0);

            bool src_is_dynamic =
                (!src.type.declarator.empty() &&
                 src.type.declarator.back().TypeAttribute == ARRAY &&
                 src.type.declarator.back().size == 0);

            size_t dest_size =
                dest_is_dynamic
                ? sizeof(View)
                : GetSizeOf(dest.type);

            uint8_t* destination_address = cache + cache_ptr;

            dest.value = destination_address;

            cache_ptr += dest_size;


            // =====================================================
            // SCALAR CONVERSION
            // =====================================================

            auto cast_scalar = [&](Type destination_type,
                                   Type source_type,
                                   uint8_t* dst,
                                   const uint8_t* source) {

                // INT -> FLOAT
                if (
                    destination_type.type == FLOAT_T &&
                    source_type.type == INT_T
                ) {
                    long long val;

                    memcpy(&val, source, sizeof(long long));

                    double converted = static_cast<double>(val);

                    memcpy(dst, &converted, sizeof(double));
                }

                // FLOAT -> INT
                else if (
                    destination_type.type == INT_T &&
                    source_type.type == FLOAT_T
                ) {
                    double val;

                    memcpy(&val, source, sizeof(double));

                    long long converted = static_cast<long long>(val);

                    memcpy(dst, &converted, sizeof(long long));
                }

                // CHAR -> INT
                else if (
                    destination_type.type == INT_T &&
                    source_type.type == CHAR_T
                ) {
                    char val;

                    memcpy(&val, source, sizeof(char));

                    long long converted = static_cast<long long>(val);

                    memcpy(dst, &converted, sizeof(long long));
                }

                // INT -> CHAR
                else if (
                    destination_type.type == CHAR_T &&
                    source_type.type == INT_T
                ) {
                    long long val;

                    memcpy(&val, source, sizeof(long long));

                    char converted = static_cast<char>(val);

                    memcpy(dst, &converted, sizeof(char));
                }

                // SAME TYPE / OTHER VALID COPY
                else {
                    memcpy(
                        dst,
                        source,
                        GetSizeOf(destination_type)
                    );
                }
            };


            // =====================================================
            // RECURSIVE ARRAY CONVERSION
            // =====================================================

            auto process_array_cast =
                [&](auto& self,
                    Type current_dest_type,
                    Type current_src_type,
                    uint8_t* dst_ptr,
                    const uint8_t* src_base) -> void {

                bool d_array =
                    !current_dest_type.declarator.empty() &&
                    current_dest_type.declarator.back().TypeAttribute == ARRAY;

                bool s_array =
                    !current_src_type.declarator.empty() &&
                    current_src_type.declarator.back().TypeAttribute == ARRAY;


                // -------------------------------------------------
                // CASE 1: BOTH ARE SCALARS
                // -------------------------------------------------

                if (!d_array && !s_array) {
                    cast_scalar(
                        current_dest_type,
                        current_src_type,
                        dst_ptr,
                        src_base
                    );

                    return;
                }


                // -------------------------------------------------
                // REMOVE OUTERMOST ARRAY DECLARATORS
                // -------------------------------------------------

                Type next_dest_type = current_dest_type;
                Type next_src_type = current_src_type;

                if (d_array)
                    next_dest_type.declarator.pop_back();

                if (s_array)
                    next_src_type.declarator.pop_back();


                // -------------------------------------------------
                // ARRAY DIMENSION INFORMATION
                // -------------------------------------------------

                bool d_dynamic =
                    d_array &&
                    current_dest_type.declarator.back().size == 0;

                bool s_dynamic =
                    s_array &&
                    current_src_type.declarator.back().size == 0;

                size_t dest_elem_size = GetSizeOf(next_dest_type);
                size_t src_elem_size = GetSizeOf(next_src_type);


                // -------------------------------------------------
                // SOURCE ARRAY DATA
                // -------------------------------------------------

                const uint8_t* src_data_ptr = src_base;

                size_t src_count = 1;

                if (s_dynamic) {
                    View src_view;

                    memcpy(&src_view, src_base, sizeof(View));

                    src_data_ptr = static_cast<const uint8_t*>(src_view.ptr);

                    // View.size represents BYTES, not elements.
                    src_count =
                        src_elem_size > 0
                        ? src_view.size / src_elem_size
                        : 0;
                }
                else if (s_array) {
                    src_count = current_src_type.declarator.back().size;

                    if (src_count == 0 && src_elem_size > 0) {
                        src_count =
                            GetSizeOf(current_src_type) / src_elem_size;
                    }
                }


                // -------------------------------------------------
                // CASE 2: ARRAY -> SCALAR
                // Convert the first element.
                // -------------------------------------------------

                if (!d_array && s_array) {
                    if (src_count == 0 || src_data_ptr == nullptr) {
                        memset(dst_ptr, 0, GetSizeOf(current_dest_type));
                        return;
                    }

                    self(
                        self,
                        current_dest_type,
                        next_src_type,
                        dst_ptr,
                        src_data_ptr
                    );

                    return;
                }


                // -------------------------------------------------
                // DESTINATION ELEMENT COUNT
                // -------------------------------------------------

                size_t total_elements;

                if (d_dynamic) {
                    // Dynamic destination inherits source length.
                    total_elements = s_array ? src_count : 1;
                }
                else {
                    total_elements =
                        current_dest_type.declarator.back().size;

                    if (total_elements == 0 && dest_elem_size > 0) {
                        total_elements =
                            GetSizeOf(current_dest_type) / dest_elem_size;
                    }
                }


                // -------------------------------------------------
                // DESTINATION ARRAY MEMORY
                // -------------------------------------------------

                uint8_t* loop_dst = dst_ptr;

                if (d_dynamic) {
                    size_t allocation_size =
                        total_elements * dest_elem_size;

                    loop_dst = new uint8_t[allocation_size];

                    View view = {
                        allocation_size,
                        loop_dst
                    };

                    memcpy(dst_ptr, &view, sizeof(View));
                }


                // -------------------------------------------------
                // ARRAY ELEMENT CONVERSION
                // -------------------------------------------------

                for (size_t i = 0; i < total_elements; i++) {

                    uint8_t* current_dst =
                        loop_dst + (i * dest_elem_size);
                    if (s_array) {

                        // Preserve the original repeating behavior
                        // when destination and source lengths differ.
                        if (src_count == 0 || src_data_ptr == nullptr) {
                            memset(current_dst, 0, dest_elem_size);
                            continue;
                        }

                        size_t src_idx = i % src_count;

                        const uint8_t* current_src =
                            src_data_ptr + (src_idx * src_elem_size);

                        self(
                            self,
                            next_dest_type,
                            next_src_type,
                            current_dst,
                            current_src
                        );
                    }
                    else {
                        // Scalar -> array broadcasting.
                        self(
                            self,
                            next_dest_type,
                            current_src_type,
                            current_dst,
                            src_base
                        );
                    }
                }
            };


            // =====================================================
            // EXECUTE CAST
            // =====================================================

            if (
                dest_is_dynamic ||
                src_is_dynamic ||
                !dest.type.declarator.empty() ||
                !src.type.declarator.empty()
            ) {
                process_array_cast(
                    process_array_cast,
                    dest.type,
                    src.type,
                    destination_address,
                    static_cast<const uint8_t*>(src.value)
                );
            }
            else {
                cast_scalar(
                    dest.type,
                    src.type,
                    destination_address,
                    static_cast<const uint8_t*>(src.value)
                );
            }


            // =====================================================
            // FINALIZE OBJECT
            // =====================================================

            dest.srcPos = x.SourceToken.pos;

            InitializeObjectFunctionPointers(this, &dest);

            return dest;
        }

        if (x.NodeType == BINOP_NODE) {
            Object left = Evaluate(x.Children[0]);
            Object right = Evaluate(x.Children[1]);
            if (left.arithmetic == nullptr || right.arithmetic == nullptr) {
                x.SourceToken.error = INVALID_OPERAND;
                Error(filename, code, x.SourceToken);
            }
            Object obj = left.arithmetic(this, &left, &right, &x.SourceToken);
            return obj; 
        }
        printf("Report this NOW!!!!!!!!!! %u", x.NodeType);
        return {Type{VOID_T, {}}};
    }
};

Object Size(Interpreter *vm, Object *x, size_t n) {
    View s;
    memcpy(&s, (x)->value, sizeof(s));
    Type l = x->type;
    l.declarator.pop_back();
    long long int size = s.size / GetSizeOfRaw(l, vm->T_array);

    Object newObj = {{INT_T, {}}, vm->cache + vm->cache_ptr};
    newObj.srcPos = x->srcPos;
    vm->InitializeObjectFunctionPointers(vm, &newObj);
    memcpy(vm->cache + vm->cache_ptr, &size, sizeof(long long));
    vm->cache_ptr += sizeof(long long);
    return newObj;
}

Object Puts(Interpreter *vm, Object *x, size_t n) {
    if (x->type.type == INT_T && x->type.declarator.empty()) {
        long long int a;
        memcpy(&a, x->value, sizeof(a));
        printf("%llu", a);
    } else {
        printf("stdlib::exception: Invalid Type for puts;");
        exit(1);
    }
    return *x;
}

void PollScope(Interpreter *x) {
    for (auto &n: x->scope) {
        for (auto &pair: n.keys) {
            printf("%s\n", pair.c_str());
        }
    }
}

Object (*SizeFn)(Interpreter *vm, Object *x, size_t n) = Size; 
Object (*PutsFn)(Interpreter *vm, Object *x, size_t n) = Puts; 

void setCffiDouble(Interpreter *interp) {
    **(Node **)(interp->scope[0].map["len(INT_T[0], )"].value) = Node{C_CALL_NODE};
    (**(Node **)(interp->scope[0].map["len(INT_T[0], )"].value)).SourceToken.value = &SizeFn;
    
    **(Node **)(interp->scope[0].map["puts(INT_T, )"].value) = Node{C_CALL_NODE};
    (**(Node **)(interp->scope[0].map["puts(INT_T, )"].value)).SourceToken.value = &PutsFn;
}

#ifdef SINGLEP 
#undef double
#undef stod
#endif
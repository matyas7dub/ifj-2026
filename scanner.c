/*
 * Lexikalna analyza pre IFJ26
 * Autor: xhankod00
 */

#include "scanner.h"
#include "error.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <limits.h>

// Struktura pre mapovanie klucovych slov
typedef struct {
    const char *keyword;
    TokenType type;
} KeywordMap;

// Tieto keywords musime kontrolovat ci to nie je len obycajny identifikator
static const KeywordMap keywords[] = {
    {"def", TOKEN_DEF},
    {"do", TOKEN_DO},
    {"else", TOKEN_ELSE},
    {"if", TOKEN_IF},
    {"import", TOKEN_IMPORT},
    {"return", TOKEN_RETURN},
    {"then", TOKEN_THEN},
    {"Unit", TOKEN_UNIT},
    {"val", TOKEN_VAL},
    {"var", TOKEN_VAR},
    {"while", TOKEN_WHILE},
    {"boolean", TOKEN_BOOLEAN},
    {"case", TOKEN_CASE},
    {"class", TOKEN_CLASS},
    {"extension", TOKEN_EXTENSION},
    {"for", TOKEN_FOR},
    {"list", TOKEN_LIST},
    {"match", TOKEN_MATCH},
    {"type", TOKEN_TYPE},
    {"int", TOKEN_INT},
    {"double", TOKEN_DOUBLE},
    {"string", TOKEN_STRING},
    {NULL, 0}
};

#define MAX_INDENT_LEVEL 255

//struktura pre uchovananie level indentovania (pocet medzier na danom leveli)
typedef struct {
    int levels[MAX_INDENT_LEVEL];
    int top;
} Indents;

//inicializacia indentovania
void indent_stack_init(Indents *indents) {
    indents->top = 0;
    indents->levels[0] = 0;
}

//zvetsenie indentu na dany pocet medzier
void indent_increase(Indents *indents, int level) {
    if (indents->top + 1 < MAX_INDENT_LEVEL) {
        indents->top++;
        indents->levels[indents->top] = level;
    } else {
        fprintf(stderr, "Chyba: prekroceny maximalny level indentu!\n");
        error_exit(99);
    }
}

//zmensenie indentu
void indent_decrease(Indents *indents) {
    if (indents->top > 0) {
        indents->top--;
    } else {
        fprintf(stderr, "Chyba: pokus o zmensenie indentu pod 0!\n");
        error_exit(99);
    }
}

//ziskanie aktualneho indentu (pocet medzier)
int indent_current_level(Indents *indents) {
    return indents->levels[indents->top];
}

// Globalny zasobnik indentov pre prave skenovany subor
static Indents g_indents;
static bool g_indents_initialized = false;
// Pocet DEDENT tokenov, ktore este treba vratit (pri znizeni o viac levelov naraz)
static int g_pending_dedents = 0;
// Stav zaciatku riadku - musi prezivat medzi volaniami get_token (riadok = vela tokenov)
static bool g_foundIndent = true; // na zaciatku suboru sme na zaciatku riadku
static int g_spaceCount = 0;

// Pozrieme sa, ci prectene slovo nie je nahodou klucove slovo
TokenType resolve_keyword(const char *lexeme) {
    int i = 0;
    while (keywords[i].keyword != NULL) {
        if (strcmp(lexeme, keywords[i].keyword) == 0) {
            return keywords[i].type;
        }
        i++;
    }
    // Ked to nie je klucove slovo, je to obycajny identifikator (napr. nazov premennej)
    return TOKEN_IDENTIFIER;
}

// Funkcia na precitanie celeho slova/identifikatora zo suboru
char *read_identifier(FILE *file, int first_char, int *current_column) {
    int capacity = 16;
    int length = 0;

    // Alokujeme si pamiatku na zaciatok
    char *buffer = malloc(capacity * sizeof(char));
    if (buffer == NULL) {
        printf("Chyba: nepodarilo sa alokovat pamat!\n");
        error_exit(99);
    }
    // Zaregistrujeme buffer, aby sa uvolnil pri chybe
    register_cleanup(free, buffer);

    buffer[length++] = (char)first_char;
    bool isNumber = true;
    bool isDecimal = false;
    int c;
    while ((c = getc(file)) != EOF) {
        (*current_column)++;

        if (c == '.') isDecimal = true;

        if (!(c >= '0' && c <= '9')) isNumber = false;

        if (isNumber == true && isDecimal == false &&
            abs(atoi(buffer)) >= INT_MAX) error_exit(1);

        // Ak to uz nie je pismeno, cislo ani podtrznik, tak koncime slovo
        if (!isalnum(c) && c != '_') {
            ungetc(c, file); // vratime ten znak spat do suboru
            (*current_column)--;
            break;
        }

        // Realokacia ak je buffer prilis maly
        if (length + 1 >= capacity) {
            capacity = capacity * 2;
            unregister_cleanup(buffer); // realloc moze uvolnit stary pointer
            char *new_buffer = realloc(buffer, capacity * sizeof(char));
            if (new_buffer == NULL) {
                printf("Chyba pri realokacii pamate!\n");
                register_cleanup(free, buffer); // zaregistrujeme spat, uvolni sa v error_exit
                error_exit(99);
            }
            buffer = new_buffer;
            register_cleanup(free, buffer);
        }
        buffer[length++] = (char)c;
    }

    buffer[length] = '\0'; // zakoncenie retazca v C
    unregister_cleanup(buffer); // buffer odteraz vlastni volajuci
    return buffer;
}

// Funkcia na citanie textoveho retazca v úvodzovkách
char *read_string(FILE *file, int *current_line, int *current_column) {
    int capacity = 32;
    int length = 0;
    bool foundEnd = false;

    char *buffer = malloc(capacity * sizeof(char));
    if (buffer == NULL) {
        printf("Chyba pamate pri stringu!\n");
        error_exit(99);
    }
    register_cleanup(free, buffer);

    int c;
    while ((c = getc(file)) != EOF) {
        (*current_column)++;

        // Ked narazime na novy riadok, musim si to tiez posunut
        if (c == '\n') {
            (*current_line)++;
            *current_column = 1;
        }

        // Ked najdeme druhu uvodzovku, tak sme skoncili
        if (c == '"') {
            foundEnd = true;
            break;
        }

        // Zatykac na escape sekvencie
        if (c == '\\') {
            int next = getc(file);
            (*current_column)++;
            switch (next) {
                case 'n':
                    c = '\n'; // nahradime backslash+n za realny newline
                    break;
                case '"':
                    c = '\"';
                    break;
                case '\\':
                    c = '\\';
                    break;
                case 'r':
                    c = '\r';
                    break;
                case 't':
                    c = '\t';
                    break;
                default:
                    error_exit(1); // buffer sa uvolni v error_exit
            }
        }

        if (length + 1 >= capacity) {
            capacity = capacity * 2;
            unregister_cleanup(buffer); // realloc moze uvolnit stary pointer
            char *new_buffer = realloc(buffer, capacity * sizeof(char));
            if (new_buffer == NULL) {
                register_cleanup(free, buffer); // zaregistrujeme spat, uvolni sa v error_exit
                error_exit(99);
            }
            buffer = new_buffer;
            register_cleanup(free, buffer);
        }
        buffer[length++] = (char)c;
    }

    if (!foundEnd) {
        error_exit(1); // buffer sa uvolni v error_exit
    }

    buffer[length] = '\0';
    unregister_cleanup(buffer); // buffer odteraz vlastni volajuci
    return buffer;
}

// Hlavna funkcia ktora vracia jeden token po druhom
int get_token(Token *token, FILE *file, int *current_line, int *current_column) {
    int c;

    // Pri prvom volani inicializujeme zasobnik indentov
    if (!g_indents_initialized) {
        indent_stack_init(&g_indents);
        g_indents_initialized = true;
    }

    // Ak pri minulom volani padlo viac dedentov naraz, vratime dalsi cakajuci DEDENT token
    if (g_pending_dedents > 0) {
        g_pending_dedents--;
        token->type = DEDENT;
        token->attribute = NULL;
        token->line = *current_line;
        token->indent = 0;
        return 1;
    }

    while ((c = getc(file)) != EOF) {
        (*current_column)++;

        // Osetrenie noveho riadku
        if (c == '\n') {
            *current_column = 1;
            (*current_line)++;
            g_foundIndent = true; // od teraz pocitame indent noveho riadku
            g_spaceCount = 0;
            continue;
        }

        if (c == '\t') {
            error_exit(1);
        }

        // Pocitame medzery len na zaciatku riadku (podla foundIndent)
        if (g_foundIndent && c == ' ') {
            g_spaceCount++;
            continue;
        }

        // Prvy normalny znak na riadku - porovname indent so zasobnikom
        if (g_foundIndent) {
            g_foundIndent = false;
            ungetc(c, file); // vratime znak, aby sa nacital ako token
            (*current_column)--;

            int current_level = indent_current_level(&g_indents);
            if (g_spaceCount > current_level) {
                indent_increase(&g_indents, g_spaceCount);
                token->type = INDENT;
                token->attribute = NULL;
                token->line = *current_line;
                token->indent = g_spaceCount;
                return 1;
            }
            else if (g_spaceCount < current_level) {
                // spocitame kolko levelov treba znizit
                int needed = 0;
                while (g_indents.top - needed > 0 && g_indents.levels[g_indents.top - needed] > g_spaceCount) {
                    needed++;
                }
                for (int i = 0; i < needed; i++) {
                    indent_decrease(&g_indents);
                }
                // ak sme pristali inde ako na g_spaceCount, je to nespravny indent
                if (indent_current_level(&g_indents) != g_spaceCount) {
                    fprintf(stderr, "Chyba: nespravny dedent (nesedi so ziadnym levelom) na riadku %d!\n", *current_line);
                    error_exit(1);
                }
                g_pending_dedents = needed - 1; // zvysne DEDENT tokeny sa vratia pri dalsich volaniach
                token->type = DEDENT;
                token->attribute = NULL;
                token->line = *current_line;
                token->indent = g_spaceCount;
                return 1;
            }
            // rovnaky indent -> pokracujeme normalne (znak je vrateny v subore)
            continue;
        }

        // Ignorujeme biele miesta (medzery v strede riadku)
        if (isspace(c)) {
            continue;
        }

        // Zapamatame si kde tento token zacal
        int token_line = *current_line;
        int token_indent = *current_column - 1;

        // Ked zacina uvodzovka, je to string
        if (c == '"') {
            char *lexeme = read_string(file, current_line, current_column);
            token->type = TYPE_STRING;
            token->line = token_line;
            token->indent = token_indent;
            token->attribute = lexeme;
            return 1;
        }

        // Kontrola komentárov (zacinaju s //)
        if (c == '/') {
            int next = getc(file);
            (*current_column)++;
            if (next == '/') {
                int comment_c;
                // Citame az kym nepride novy riadok alebo koniec suboru
                while ((comment_c = getc(file)) != '\n' && comment_c != EOF) {
                    (*current_column)++;
                }
                if (comment_c == '\n') {
                    (*current_line)++;
                    *current_column = 1;
                }
                continue; // preskocime cely komentar a ideme dalej
            }
            ungetc(next, file);
            (*current_column)--;
        }

        // Ak to zacina pismenom alebo podtrzikom, je to bud klucove slovo alebo identifikator
        if (isalpha(c) || c == '_') {
            char *lexeme = read_identifier(file, c, current_column);
            token->type = resolve_keyword(lexeme);
            token->line = token_line;
            token->indent = token_indent;

            if (token->type == TOKEN_IDENTIFIER) {
                token->attribute = lexeme; // Ulozime len ak je to ozaj premenna/funkcia
            } else {
                free(lexeme); // Klucove slova nepotrebuju attribute v pamati
                token->attribute = NULL;
            }
            return 1;
        }

        // Ak to zacina cislom, zatial to beriem ako obycajny INT
        if (c >= '0' && c <= '9') {
            char *lexeme = read_identifier(file, c, current_column);
            token->type = TYPE_INT;
            token->line = token_line;
            token->indent = token_indent;
            token->attribute = lexeme;
            return 1;
        }

        // Tu riesime vsetky ostatne symboly cez switch
        switch (c) {
            case '>': {
                int next = getc(file);
                (*current_column)++;
                if (next == '=') {
                    token->type = SYMBOL_GREATER_OR_EQUAL;
                } else {
                    ungetc(next, file);
                    (*current_column)--;
                    token->type = SYMBOL_GREATER;
                }
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            }
            case '<': {
                int next = getc(file);
                (*current_column)++;
                if (next == '=') {
                    token->type = SYMBOL_LESS_OR_EQUAL;
                } else {
                    ungetc(next, file);
                    (*current_column)--;
                    token->type = SYMBOL_LESS;
                }
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            }
            case '=': {
                int next = getc(file);
                (*current_column)++;
                if (next == '=') {
                    token->type = SYMBOL_EQUALS;
                } else {
                    ungetc(next, file);
                    (*current_column)--;
                    token->type = SYMBOL_ASSIGN;
                }
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            }
            case '(':
                token->type = SYMBOL_OPENING_ROUND_BRACKET;
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            case ')':
                token->type = SYMBOL_CLOSING_ROUND_BRACKET;
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            case '{':
                token->type = SYMBOL_OPENING_COMPLEX_BRACKET;
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            case '}':
                token->type = SYMBOL_CLOSING_COMPLEX_BRACKET;
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            case ':':
                token->type = SYMBOL_DOUBLE_DOTS;
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            case ';':
                token->type = SYMBOL_SEMICOLON;
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            case '*':
                token->type = SYMBOL_MULTIPLY;
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            case '+':
                token->type = SYMBOL_PLUS;
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            case '-':
                token->type = SYMBOL_MINUS;
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            case '.':
                token->type = SYMBOL_DOT;
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            case '@':
                int m = getc(file);
                if (m != 'm') {
                    ungetc(m, file);
                }
                int a = getc(file);
                if (a != 'a') {
                    ungetc(a, file);
                    ungetc(m, file);
                }
                int i = getc(file);
                if (i != 'i') {
                    ungetc(i, file);
                    ungetc(a, file);
                    ungetc(m, file);
                }
                int n = getc(file);
                if (n != 'n') {
                    ungetc(n, file);
                    ungetc(i, file);
                    ungetc(a, file);
                    ungetc(m, file);
                }
                token->type = SYMBOL_MAIN;
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            default:
                error_exit(1);
        }
    }

    // Na konci suboru najprv zavrieme vsetky otvorene indenty
    if (g_indents.top > 0 || g_pending_dedents > 0) {
        if (g_pending_dedents > 0) {
            g_pending_dedents--; // level uz bol znizeny pri detekcii dedentu
        } else {
            indent_decrease(&g_indents);
        }
        token->type = DEDENT;
        token->attribute = NULL;
        token->line = *current_line;
        token->indent = 0;
        return 1;
    }

    // Ked uz nie je co citat, vratime EOF token
    token->type = SYMBOL_EOF;
    token->attribute = NULL;
    token->line = *current_line;
    token->indent = *current_column;
    return 0;
}

// Uvolni cele pole tokenov vratane ich atributov
static void free_tokens_internal(void *data) {
    Tokens *tokens = (Tokens *)data;
    for (uint32_t i = 0; i < tokens->length; i++) {
        free(tokens->arrayPtr[i].attribute);
    }
    free(tokens->arrayPtr);
    tokens->arrayPtr = NULL;
    tokens->length = 0;
}

void free_tokens(Tokens *tokens) {
    unregister_cleanup(tokens);
    free_tokens_internal(tokens);
}

// Main funkcia odkial sa to cele spusta
Tokens get_tokens(FILE *file) {
    int current_line = 1;
    int current_column = 1;
    Token t;

    Tokens tokens;
    tokens.capacity = 256;
    tokens.length = 0;
    tokens.arrayPtr = malloc(tokens.capacity * sizeof(Token));
    if (tokens.arrayPtr == NULL) {
        printf("Chyba: nepodarilo sa alokovat pamat!\n");
        error_exit(99);
    }
    // Zaregistrujeme, aby sa pole tokenov (aj atributy) uvolnilo pri chybe
    register_cleanup(free_tokens_internal, &tokens);

    while (get_token(&t, file, &current_line, &current_column)) {
        tokens.arrayPtr[tokens.length] = t;
        tokens.length++;
        if (tokens.length + 1 >= tokens.capacity) {
            tokens.capacity = tokens.capacity * 2;
            Token *new_buffer = realloc(tokens.arrayPtr, tokens.capacity * sizeof(Token));
            if (new_buffer == NULL) {
                printf("Chyba pri realokacii pamate!\n");
                error_exit(99); // pole sa uvolni v error_exit
            }
            tokens.arrayPtr = new_buffer;
        }

        if (t.type == SYMBOL_EOF) {
            break;
        }
    }
    unregister_cleanup(&tokens); // pole odteraz vlastni volajuci
    return tokens;
}
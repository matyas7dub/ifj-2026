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
#include <errno.h>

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
    {"true", TOKEN_TRUE},
    {"false", TOKEN_FALSE},
    {"null", TOKEN_NULL},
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
        fprintf(stderr, "Chyba: nepodarilo sa alokovat pamat!\n");
        error_exit(99);
    }
    // Zaregistrujeme buffer, aby sa uvolnil pri chybe
    register_cleanup(free, buffer);

    buffer[length++] = (char)first_char;
    bool isNumber = (first_char >= '0' && first_char <= '9');
    int c;
    while ((c = getc(file)) != EOF) {
        (*current_column)++;

        // Znamienko exponentu patri len hned za 'e'/'E' v cisle (napr. 1.5e-2)
        bool isExpSign = isNumber && (c == '+' || c == '-') &&
                         (buffer[length - 1] == 'e' || buffer[length - 1] == 'E');

        // Ak to uz nie je pismeno, cislo, podtrznik, bodka v cisle alebo znamienko exponentu, koncime slovo
        // (bodka patri len cislam, inak napr. obj.method)
        if (!(isalnum(c) || c == '_' || (isNumber && c == '.') || isExpSign)) {
            ungetc(c, file); // vratime ten znak spat do suboru
            (*current_column)--;
            break;
        }

        // Pismeno v cisle (mimo 'e' exponentu) konci jeho platnost ako cisla
        if (isNumber && isalpha(c) && c != 'e' && c != 'E') {
            isNumber = false;
        }

        // Realokacia ak je buffer prilis maly
        if (length + 1 >= capacity) {
            capacity = capacity * 2;
            unregister_cleanup(buffer); // realloc moze uvolnit stary pointer
            char *new_buffer = realloc(buffer, capacity * sizeof(char));
            if (new_buffer == NULL) {
                fprintf(stderr, "Chyba pri realokacii pamate!\n");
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

// Zisti hodnotu hexadescimalnej cislice, -1 ak to nie je hexa cislica
static int hex_value(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Funkcia na citanie textoveho retazca v úvodzovkách
char *read_string(FILE *file, int *current_line, int *current_column) {
    int capacity = 32;
    int length = 0;
    bool foundEnd = false;

    char *buffer = malloc(capacity * sizeof(char));
    if (buffer == NULL) {
        fprintf(stderr, "Chyba pamate pri stringu!\n");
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
                case 'x': {
                    // Hexadecimalna escape sekvencia \xNN
                    int h1 = getc(file);
                    (*current_column)++;
                    int h2 = getc(file);
                    (*current_column)++;
                    int v1 = hex_value(h1);
                    int v2 = hex_value(h2);
                    if (v1 < 0 || v2 < 0) {
                        fprintf(stderr, "Chyba: nespravna hexa escape sekvencia na riadku %d!\n",
                                *current_line);
                        error_exit(1); // buffer sa uvolni v error_exit
                    }
                    c = (char)(v1 * 16 + v2);
                    break;
                }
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

// Funkcia na citanie viacriadkoveho textoveho retazca """  """ (bez escape sekvencii)
char *read_multiline_string(FILE *file, int *current_line, int *current_column) {
    int capacity = 32;
    int length = 0;
    int quote_run = 0; // pocet po sebe iducich uvodzoviek

    char *buffer = malloc(capacity * sizeof(char));
    if (buffer == NULL) {
        fprintf(stderr, "Chyba pamate pri stringu!\n");
        error_exit(99);
    }
    register_cleanup(free, buffer);

    int c;
    while ((c = getc(file)) != EOF) {
        (*current_column)++;

        // Ked narazime na novy riadok, musime si to posunut (multiline string moze mat viac riadkov)
        if (c == '\n') {
            (*current_line)++;
            *current_column = 1;
        }

        // Tri po sebe iduce uvodzovky koncia string
        if (c == '"') {
            quote_run++;
            if (quote_run == 3) {
                buffer[length] = '\0'; // prve dve uvodzovky sme neulozili, string konci
                unregister_cleanup(buffer);
                return buffer;
            }
            continue; // prvu a druhu uvodzovku este neukladame (mozu byt zaciatkom konca)
        }

        // Dopredu pridame pripadne pockane uvodzovky
        while (quote_run > 0) {
            if (length + 1 >= capacity) {
                capacity = capacity * 2;
                unregister_cleanup(buffer);
                char *new_buffer = realloc(buffer, capacity * sizeof(char));
                if (new_buffer == NULL) {
                    register_cleanup(free, buffer);
                    fprintf(stderr, "Chyba pri realokacii pamate!\n");
                    error_exit(99);
                }
                buffer = new_buffer;
                register_cleanup(free, buffer);
            }
            buffer[length++] = '"';
            quote_run--;
        }

        if (length + 1 >= capacity) {
            capacity = capacity * 2;
            unregister_cleanup(buffer);
            char *new_buffer = realloc(buffer, capacity * sizeof(char));
            if (new_buffer == NULL) {
                register_cleanup(free, buffer);
                fprintf(stderr, "Chyba pri realokacii pamate!\n");
                error_exit(99);
            }
            buffer = new_buffer;
            register_cleanup(free, buffer);
        }
        buffer[length++] = (char)c;
    }

    // EOF pred ukoncovacim """
    fprintf(stderr, "Chyba: neukonceny viacriadkovy string!\n");
    error_exit(1);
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

        // Ked zacina uvodzovka, je to string (klasicky "" alebo viacriadkovy """")
        if (c == '"') {
            bool multiline = false;
            int next1 = getc(file);
            (*current_column)++;
            if (next1 == '"') {
                int next2 = getc(file);
                (*current_column)++;
                if (next2 == '"') {
                    multiline = true;
                } else {
                    ungetc(next2, file); // platilo: "" a nasleduje dalsi znak
                    (*current_column)--;
                }
            }

            char *lexeme;
            if (multiline) {
                lexeme = read_multiline_string(file, current_line, current_column);
            } else {
                ungetc(next1, file); // vratime prvy znak obsahu, precita ho read_string
                (*current_column)--;
                lexeme = read_string(file, current_line, current_column);
            }
            token->type = TYPE_STRING;
            token->line = token_line;
            token->indent = token_indent;
            token->attribute = lexeme;
            return 1;
        }

        // Kontrola komentarov a delenia (zacina s /)
        if (c == '/') {
            int next = getc(file);
            (*current_column)++;

            // Riadkovy komentar //
            if (next == '/') {
                int comment_c;
                // Citame az kym nepride novy riadok alebo koniec suboru
                while ((comment_c = getc(file)) != '\n' && comment_c != EOF) {
                    (*current_column)++;
                }
                if (comment_c == '\n') {
                    (*current_line)++;
                    *current_column = 1;
                    g_foundIndent = true; // komentar zozral novy riadok - reset indentovania
                    g_spaceCount = 0;
                }
                continue; // preskocime cely komentar a ideme dalej
            }

            // Blokovy komentar /* */ - moze byt vnoreny
            if (next == '*') {
                int depth = 1;
                bool hasNewline = false;
                int prev = 0;
                int cc;
                while (depth > 0 && (cc = getc(file)) != EOF) {
                    (*current_column)++;
                    if (cc == '\n') {
                        hasNewline = true;
                        (*current_line)++;
                        *current_column = 1;
                    }
                    if (prev == '*' && cc == '/') {
                        depth--; // koniec vnorenia
                        cc = 0;
                    } else if (prev == '/' && cc == '*') {
                        depth++; // zaciatok vnorenia
                        cc = 0;
                    }
                    prev = cc;
                }
                if (depth > 0) {
                    fprintf(stderr, "Chyba: neukonceny blokovy komentar na riadku %d!\n", token_line);
                    error_exit(1);
                }
                if (hasNewline) {
                    // Komentar s novym riadkom sa chova ako koniec riadku -
                    // za nim mozu byt do konca riadku len biele miesta
                    int rest;
                    while ((rest = getc(file)) != '\n' && rest != EOF) {
                        (*current_column)++;
                        if (rest == '\t') {
                            fprintf(stderr, "Chyba: tabulator na riadku %d!\n", *current_line);
                            error_exit(1);
                        }
                        if (!isspace(rest)) {
                            fprintf(stderr, "Chyba: token za koncom viacriadkoveho komentara (riadok %d)!\n",
                                    *current_line);
                            error_exit(1);
                        }
                    }
                    if (rest == '\n') {
                        (*current_line)++;
                        *current_column = 1;
                        g_foundIndent = true; // zacina novy riadok
                        g_spaceCount = 0;
                    }
                    continue;
                }
                // In-line blokovy komentar sa chova ako jeden biely znak
                continue;
            }

            // Inak je to delenie /
            ungetc(next, file);
            (*current_column)--;
            token->type = SYMBOL_DIVIDE;
            token->attribute = NULL;
            token->line = token_line;
            token->indent = token_indent;
            return 1;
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

        // Ak to zacina cislom, je to INT alebo DOUBLE (bodka/exponent)
        if (c >= '0' && c <= '9') {
            char *lexeme = read_identifier(file, c, current_column);
            bool isDouble = strchr(lexeme, '.') != NULL ||
                            strchr(lexeme, 'e') != NULL || strchr(lexeme, 'E') != NULL;
            token->type = isDouble ? TYPE_DOUBLE : TYPE_INT;
            token->line = token_line;
            token->indent = token_indent;
            token->attribute = lexeme;
            if (!isDouble) {
                // kontrola pretecenia celeho cisla
                char *end = NULL;
                long value = strtol(lexeme, &end, 10);
                if (end == lexeme || *end != '\0' || errno == ERANGE || value > INT_MAX) {
                    fprintf(stderr, "Chyba: nespravny alebo prevelky integer '%s' na riadku %d!\n",
                            lexeme, token_line);
                    error_exit(1);
                }
            }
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
            case '@': {
                // Ocakavame presne @main, inak lexikalna chyba
                const char *word = "main";
                for (int w = 0; word[w] != '\0'; w++) {
                    int ch = getc(file);
                    (*current_column)++;
                    if (ch != word[w]) {
                        fprintf(stderr, "Chyba: ocakavane @main na riadku %d!\n", token_line);
                        error_exit(1);
                    }
                }
                token->type = SYMBOL_MAIN;
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            }
            case '!': {
                int next = getc(file);
                (*current_column)++;
                if (next == '=') {
                    token->type = SYMBOL_NOT_EQUALS;
                } else {
                    ungetc(next, file);
                    (*current_column)--;
                    token->type = SYMBOL_NOT;
                }
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            }
            case '&': {
                int next = getc(file);
                (*current_column)++;
                if (next != '&') {
                    fprintf(stderr, "Chyba: ocakavane && na riadku %d!\n", token_line);
                    error_exit(1);
                }
                token->type = SYMBOL_AND;
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            }
            case '|': {
                int next = getc(file);
                (*current_column)++;
                if (next != '|') {
                    fprintf(stderr, "Chyba: ocakavane || na riadku %d!\n", token_line);
                    error_exit(1);
                }
                token->type = SYMBOL_OR;
                token->attribute = NULL;
                token->line = token_line;
                token->indent = token_indent;
                return 1;
            }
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
        fprintf(stderr, "Chyba: nepodarilo sa alokovat pamat!\n");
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
                fprintf(stderr, "Chyba pri realokacii pamate!\n");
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
/*
 * Jednoduchy lexer pre IFJ26
 * Autor: xhankod00
 * Kompilacia: gcc main.c -Wall -Werror -o run
 * Spustenie: ./run code
 */

#include "scanner.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

// Zoznam vsetkych moznych tokenov, ktore nas lexer zatial vie rozoznat
typedef enum {
    TOKEN_DEF,
    TOKEN_DO,
    TOKEN_DOUBLE,
    TOKEN_ELSE,
    TOKEN_IF,
    TOKEN_IMPORT,
    TOKEN_INT,
    TOKEN_RETURN,
    TOKEN_STRING,
    TOKEN_THEN,
    TOKEN_UNIT,
    TOKEN_VAL,
    TOKEN_VAR,
    TOKEN_WHILE,
    TOKEN_BOOLEAN,
    TOKEN_CASE,
    TOKEN_CLASS,
    TOKEN_EXTENSION,
    TOKEN_FOR,
    TOKEN_LIST,
    TOKEN_MATCH,
    TOKEN_TYPE,
    TOKEN_IDENTIFIER,
    TOKEN_EOF,
    TOKEN_GT,
    TOKEN_GTE,
    TOKEN_EQ,
    TOKEN_ASSIGN,
    TOKEN_OB,   // otvaracia zátvorka (
    TOKEN_CB,   // zatvaracia zátvorka )
    TOKEN_DD,   // dvojbodka :
    TOKEN_AT,   // zavinac @
    TOKEN_DOT,  // bodka .
    MINUS,
    MULTIPLY,
    STRING,
    INT,
    BOOLEAN,
    DOUBLE
} TokenType;

// Pole nazvov tokenov kvoli vypisu (musi ist presne v takom poradi ako enum hore!)
const char *token_type_names[] = {
    "TOKEN_DEF", "TOKEN_DO", "TOKEN_DOUBLE", "TOKEN_ELSE", "TOKEN_IF",
    "TOKEN_IMPORT", "TOKEN_INT", "TOKEN_RETURN", "TOKEN_STRING", "TOKEN_THEN",
    "TOKEN_UNIT", "TOKEN_VAL", "TOKEN_VAR", "TOKEN_WHILE", "TOKEN_BOOLEAN",
    "TOKEN_CASE", "TOKEN_CLASS", "TOKEN_EXTENSION", "TOKEN_FOR", "TOKEN_LIST",
    "TOKEN_MATCH", "TOKEN_TYPE", "TOKEN_IDENTIFIER", "TOKEN_EOF", "TOKEN_GT",
    "TOKEN_GTE", "TOKEN_EQ", "TOKEN_ASSIGN", "TOKEN_OB", "TOKEN_CB",
    "TOKEN_DD", "TOKEN_AT", "TOKEN_DOT", "MINUS", "MULTIPLY",
    "STRING", "INT", "BOOLEAN", "DOUBLE"
};

// Struktura pre mapovanie klucovych slov
typedef struct {
    const char *keyword;
    TokenType type;
} KeywordMap;

// Tieto keywords musime kontrolovat ci to nie je len obycajny identifikator
static const KeywordMap keywords[] = {
    {"def", TOKEN_DEF},
    {"do", TOKEN_DO},
    {"double", TOKEN_DOUBLE},
    {"else", TOKEN_ELSE},
    {"if", TOKEN_IF},
    {"import", TOKEN_IMPORT},
    {"int", TOKEN_INT},
    {"return", TOKEN_RETURN},
    {"string", TOKEN_STRING},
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
    {NULL, 0}
};

// Toto je struktura pre jeden token, ukladame tu aj riadok a stlpec kvoli chybam
typedef struct {
    TokenType type;
    char *attribute; // sem davame napriklad hodnotu cisla alebo text stringu
    int line;
    int column;
} Token;

// Pomocna funkcia na pekny vypis tokenu do konzoly
void print_token(Token t) {
    const char *type_name = "UNKNOWN";

    // Safety check aby nam to nespadlo, keby daco
    if (t.type >= 0 && (size_t)t.type < (sizeof(token_type_names) / sizeof(token_type_names[0]))) {
        type_name = token_type_names[t.type];
    }

    printf("Token [Type: %s", type_name);
    if (t.attribute != NULL) {
        printf(", Attribute: \"%s\"", t.attribute);
    }
    printf(", Line: %d, Col: %d]\n", t.line, t.column);
}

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
        exit(1);
    }

    buffer[length++] = (char)first_char;

    int c;
    while ((c = getc(file)) != EOF) {
        (*current_column)++;

        // Ak to uz nie je pismeno, cislo ani podtrznik, tak koncime slovo
        if (!isalnum(c) && c != '_') {
            ungetc(c, file); // vratime ten znak spat do suboru
            (*current_column)--;
            break;
        }

        // Realokacia ak je buffer prilis maly
        if (length + 1 >= capacity) {
            capacity = capacity * 2;
            char *new_buffer = realloc(buffer, capacity * sizeof(char));
            if (new_buffer == NULL) {
                printf("Chyba pri realokacii pamate!\n");
                free(buffer);
                exit(1);
            }
            buffer = new_buffer;
        }
        buffer[length++] = (char)c;
    }

    buffer[length] = '\0'; // zakoncenie retazca v C
    return buffer;
}

// Funkcia na citanie textoveho retazca v úvodzovkách
char *read_string(FILE *file, int *current_line, int *current_column) {
    int capacity = 32;
    int length = 0;

    char *buffer = malloc(capacity * sizeof(char));
    if (buffer == NULL) {
        printf("Chyba pamate pri stringu!\n");
        exit(1);
    }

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
            break;
        }

        // Zatykac na escape sekvencie (zatial len \n)
        if (c == '\\') {
            int next = getc(file);
            (*current_column)++;
            if (next == EOF) {
                break;
            }
            if (next == 'n') {
                c = '\n'; // nahradime backslash+n za realny newline
            }
        }

        if (length + 1 >= capacity) {
            capacity = capacity * 2;
            char *new_buffer = realloc(buffer, capacity * sizeof(char));
            if (new_buffer == NULL) {
                free(buffer);
                exit(1);
            }
            buffer = new_buffer;
        }
        buffer[length++] = (char)c;
    }

    buffer[length] = '\0';
    return buffer;
}

// Hlavna funkcia ktora vracia jeden token po druhom
int get_token(Token *token, FILE *file, int *current_line, int *current_column) {
    int c;

    while ((c = getc(file)) != EOF) {
        (*current_column)++;

        // Osetrenie noveho riadku
        if (c == '\n') {
            *current_column = 1;
            (*current_line)++;
            continue;
        }

        // Ignorujemebie biele miesta (medzery, tabulatory)
        if (isspace(c)) {
            continue;
        }

        // Zapamatame si kde tento token zacal
        int token_line = *current_line;
        int token_column = *current_column - 1;

        // Ked zacina uvodzovka, je to string
        if (c == '"') {
            char *lexeme = read_string(file, current_line, current_column);
            token->type = STRING;
            token->line = token_line;
            token->column = token_column;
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
            token->column = token_column;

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
            token->type = INT;
            token->line = token_line;
            token->column = token_column;
            token->attribute = lexeme;
            return 1;
        }

        // Tu riesime vsetky ostatne symboly cez switch
        switch (c) {
            case '>': {
                int next = getc(file);
                (*current_column)++;
                if (next == '=') {
                    token->type = TOKEN_GTE; // vacsie alebo rovne >=
                } else {
                    ungetc(next, file);
                    (*current_column)--;
                    token->type = TOKEN_GT;  // iba vacsie >
                }
                token->attribute = NULL;
                token->line = token_line;
                token->column = token_column;
                return 1;
            }
            case '=': {
                int next = getc(file);
                (*current_column)++;
                if (next == '=') {
                    token->type = TOKEN_EQ;     // porovnanie ==
                } else {
                    ungetc(next, file);
                    (*current_column)--;
                    token->type = TOKEN_ASSIGN; // priradenie =
                }
                token->attribute = NULL;
                token->line = token_line;
                token->column = token_column;
                return 1;
            }
            case '(':
                token->type = TOKEN_OB;
                token->attribute = NULL;
                token->line = token_line;
                token->column = token_column;
                return 1;
            case ')':
                token->type = TOKEN_CB;
                token->attribute = NULL;
                token->line = token_line;
                token->column = token_column;
                return 1;
            case ':':
                token->type = TOKEN_DD;
                token->attribute = NULL;
                token->line = token_line;
                token->column = token_column;
                return 1;
            case '*':
                token->type = MULTIPLY;
                token->attribute = NULL;
                token->line = token_line;
                token->column = token_column;
                return 1;
            case '-':
                token->type = MINUS;
                token->attribute = NULL;
                token->line = token_line;
                token->column = token_column;
                return 1;
            case '.':
                token->type = TOKEN_DOT;
                token->attribute = NULL;
                token->line = token_line;
                token->column = token_column;
                return 1;
            case '@':
                token->type = TOKEN_AT;
                token->attribute = NULL;
                token->line = token_line;
                token->column = token_column;
                return 1;
            default:
                // Ked najdeme daco divne, zatial to len ignorujeme (alebo by sme mali hodit error)
                break;
        }
    }

    // Ked uz nie je co citat, vratime EOF token
    token->type = TOKEN_EOF;
    token->attribute = NULL;
    token->line = *current_line;
    token->column = *current_column;
    return 0;
}

// Main funkcia odkial sa to cele spusta
int main(int argc, char *argv[]) {
    FILE *file = stdin;

    // Skontrolujeme ci nam clovek zadal subor ako argument
    if (argc > 1) {
        file = fopen(argv[1], "r");
        if (file == NULL) {
            printf("Chyba: Nepodarilo sa otvorit subor %s\n", argv[1]);
            return 1;
        }
    } else {
        printf("Pouzi to prosim takto: %s <nazov_suboru>\n", argv[0]);
        return 1;
    }

    int current_line = 1;
    int current_column = 1;
    Token t;

    // Cyklus ktory tahá tokeny zo suboru kym neskonci
    while (get_token(&t, file, &current_line, &current_column)) {
        print_token(t);

        // Netreba zabudnut uvolnit pamat z atributu, ak nejaka bola alokovana
        if (t.attribute != NULL) {
            free(t.attribute);
        }

        if (t.type == TOKEN_EOF) {
            break;
        }
    }

    // Na konci nezabudneme zatvorit subor
    if (file != stdin) {
        fclose(file);
    }

    return 0;
}
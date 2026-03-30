/*
Assignment:
HW4 - Complete Parser and Code Generator for PL/0
      (with Procedures, Call, and Else)

Author(s): Giovana Medeiros Castro

Language: C (only)

To Compile:
   Scanner:
     gcc -O2 -std=c11 -o lex lex.c
   Parser/Code Generator:
     gcc -O2 -std=c11 -o parsercodegen_complete parsercodegen_complete.c
   Virtual Machine:
     gcc -O2 -std=c11 -o vm vm.c

To Execute (on Eustis):
   ./lex <input_file.txt>
   ./parsercodegen_complete
   ./vm elf.txt

where:
   <input_file.txt> is the path to the PL/0 source program

Notes:
   - lex.c accepts ONE command-line argument (input PL/0 source file)
   - parsercodegen_complete.c accepts NO command-line arguments
   - Input filename is hard-coded in parsercodegen_complete.c
   - Implements recursive-descent parser for extended PL/0 grammar
   - Supports procedures, call statements, and if-then-else
   - Generates PM/0 assembly code (see Appendix A for ISA)
   - VM must support EVEN instruction (OPR 0 11)
   - All development and testing performed on Eustis

Class: COP3402 - System Software - Fall 2025

Instructor: Dr. Jie Lin

Due Date: Friday, November 21, 2025 at 11:59 PM ET
*/


#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <stdbool.h>

// Defines all recognized symbols in PL/0 lexical analyzer
typedef enum {
    skipsym = 1 , // Skip / ignore token
    identsym = 2, // Identifier
    numbersym = 3, // Number
    plussym = 4, // +
    minussym = 5, // -
    multsym = 6, // *
    slashsym = 7, // /
    eqsym = 8, // =
    neqsym = 9, // <>
    lessym = 10, // <
    leqsym = 11, // <=
    gtrsym = 12, // >
    geqsym = 13, // >=
    lparentsym = 14, // (
    rparentsym = 15, // )
    commasym = 16, // ,
    semicolonsym = 17, // ;
    periodsym = 18, // .
    becomessym = 19, // :=
    beginsym = 20, // begin
    endsym = 21, // end
    ifsym = 22, // if
    fisym = 23, // fi
    thensym = 24, // then
    whilesym = 25, // while
    dosym = 26, // do
    callsym = 27, // cal
    constsym = 28, // const
    varsym = 29, // var
    procsym = 30, // procedure
    writesym = 31, // write
    readsym = 32, // read
    elsesym = 33, // else
    evensym = 34,// even
} TokenType;

// Token struct
typedef struct {
    int type; 
    char lexeme[50];
} Token; 

int isDoubleSymbol (char ch, char ch2){

    // Checks if a sequence of two characters is a valid double symbol and returns its value
    if (ch == '<' && ch2 == '>')
        return neqsym;
    if (ch == '<' && ch2 == '=')
        return leqsym;
    if (ch == '>' && ch2 == '=')
        return geqsym; 
    if (ch == ':' && ch2 == '=')
        return becomessym;
    return 0; 

}

int isSymbol(char *input, int idx){
    
    // Handles double symbols first 
    char ch = input[idx];
    char ch2; 
    if (input[idx + 1] != '\0'){
        ch2 = input[idx +1];
    } else {
        ch2 = 0;
    }

    int tmp = isDoubleSymbol(ch, ch2);
    if (tmp){
        return tmp;
    }

    // Checks if a character is a valid symbol and returns its value
    char symbol = input[idx];
    switch(symbol){
        case '+':
            return plussym; 
            break; 
        case '-':
            return minussym;
            break;
        case '*':
            return multsym;
            break;
        case '/':
            return slashsym;
            break;
        case '=':
            return eqsym; 
            break;
        case '(':
            return lparentsym; 
            break; 
        case ')':
            return rparentsym;
            break;
        case ',':
            return commasym; 
            break;
        case ';':
            return semicolonsym;
            break; 
        case '.':
            return periodsym; 
            break;
        case '<':
            return lessym;
            break;
        case '>':
            return gtrsym;
            break;
        default:
            return 0; // Invalid Symbol 
    }

}

int isReserved (char *words){

    // Checks if identifier is a reserved word and returns its value
    if (strcmp(words, "begin") == 0){
        return beginsym;
    } else if (strcmp(words, "end") == 0){
        return endsym;
    } else if (strcmp(words, "if") == 0){
        return ifsym;
    } else if (strcmp(words, "fi") == 0){
        return fisym; 
    } else if (strcmp(words, "then") == 0){
        return thensym; 
    } else if (strcmp(words, "while") == 0){
        return whilesym; 
    } else if (strcmp(words, "do") == 0){
        return dosym; 
    } else if (strcmp(words, "call") == 0){
        return callsym; 
    } else if (strcmp(words, "const") == 0){
        return constsym; 
    } else if (strcmp(words, "var") == 0){
        return varsym; 
    } else if (strcmp(words, "procedure") == 0){
        return procsym; 
    } else if (strcmp(words, "write") == 0){
        return writesym; 
    } else if (strcmp(words, "read") == 0){
        return readsym; 
    } else if (strcmp(words, "else") == 0){
        return elsesym; 
    } else if (strcmp(words, "even") == 0){
        return evensym; 
    } else {
        return 0; // Not reserved word
    }

}

// Checks if invalid to print error message
int isTokenValid(char *input){
    
    int len = strlen(input);

    // Checks if identifier > 11
    if(isalpha(input[0]) && len > 11)
        return -1;

    // Checks if number length > 5
    if(isdigit(input[0]) && len >5)
        return -2;
    
    //passes
    return 1;

}

// Main lexical analyzer --> assigns token types
void lexicalAnalyzer(char input[][50], int count, Token tokens[]) {
    
    for (int i = 0; i < count; i++) {
        int len = strlen(input[i]); 
        strncpy(tokens[i].lexeme, input[i], 49);
        tokens[i].lexeme[49]='\0';

        // Type = 0 if invalid length
        int valid = isTokenValid(input[i]);
        if(valid==-1 || valid==-2){
            tokens[i].type = skipsym; 
            continue;
        }

        if (isdigit(input[i][0])) {
            tokens[i].type = numbersym;
        } 
        else if (isalpha(input[i][0])) {
            int tmp = isReserved(input[i]);
            if (tmp != 0) {
                tokens[i].type = tmp;
            } else {
                tokens[i].type = identsym;
            }
        } 
        else {
            int tmp2 = isSymbol(input[i], 0);
            if (tmp2 != 0) {
                tokens[i].type = tmp2;
            } else {
                tokens[i].type = skipsym;
            }
        }
    }

}

void printLexemeTable(Token tokens[], int count, FILE *out){
    
    // Print lexeme table
    // printf("Lexeme Table:\n\n");
    // printf("%-10s", "lexeme");
    // printf("%s\n", "token type");

    for(int i = 0; i < count; i++){
        // printf("%-10s", tokens[i].lexeme);

        int tmp = isTokenValid(tokens[i].lexeme);
        if (tmp == -1) {
            // printf("Identifier too long\n");
            continue;
        } else if (tmp == -2) {
            // printf("Number too long\n");
            continue;
        } 
        
        if (!isalpha(tokens[i].lexeme[0]) && !isdigit(tokens[i].lexeme[0]) && isSymbol(tokens[i].lexeme, 0) == 0){
            // printf("Invalid Symbol\n");
            continue;
        }
        
        // printf("%-10d\n", tokens[i].type);
    }

    // Print and write token list
    // printf("\n");
    // printf("Token List:\n\n");
    for(int j = 0; j < count; j++){
        // Valid
        if(tokens[j].type != 0){
            // Prints everything but no-token cases 
            if(tokens[j].type == identsym || tokens[j].type == numbersym){
                // printf("%d %s\n", tokens[j].type, tokens[j].lexeme);
                fprintf(out, "%d %s\n", tokens[j].type, tokens[j].lexeme);
            } else {
                // printf("%d\n", tokens[j].type);
                fprintf(out, "%d\n", tokens[j].type);
            }
        }
    }
    fclose(out);

}

int main (int argc, char *argv[]) {

    // Checks for correct number of arguments
    if (argc != 2){
        printf("Wrong number of arguments");
        return 1;
    }

    FILE *file = fopen(argv[1], "r");
    if (file == NULL){
        printf("Failed to open input file");
        return 1; 
    }

    // Creates tokens.txt output file 
    FILE *out = fopen("tokens.txt", "w");
    if (out == NULL){
        printf("Failed to create tokens.txt\n");
        return 1; 
    }

    // Prints original source program 
    // printf("Source Program:\n\n");
    // int c; 
    // while ((c = fgetc(file)) != EOF){
        // putchar(c);
    //}
    // printf ("\n\n");

    rewind(file);

    // Reads and splits input into tokens 
    int tmp; 
    char input[500][50]; 
    int count = 0;
    char reading[50];
    int idx = 0;

    while((tmp = fgetc(file)) != EOF){
        if(isspace(tmp)){
            // End of word
            if(idx > 0){
                reading[idx] = '\0';
                strcpy(input[count++], reading); 
                idx = 0;
            }
            continue;
        }
        else if(isalnum(tmp)){
            // Alphanumeric characters build identifiers/numbers
            reading[idx++] = tmp;  
        } 
        else if(tmp == '/' ) {
            // Handles comments
            int check = fgetc(file);
            if(check == '*'){
                // Skip comment until it ends */
                int prev = 0;
                while ((tmp = fgetc(file)) != EOF) {
                    if (prev == '*' && tmp == '/') {
                        break;
                    }
                    prev = tmp;
                } 
            }
            else{
                if (check != EOF){
                    ungetc(check, file); 
                }
                reading[0] = '/';
                reading[1] = '\0';
                strcpy(input[count++], reading); 
            }
        } 
        else if (idx > 0){
            // Stores previously built word
            reading[idx] = '\0';
            strcpy(input[count++], reading); 
            idx = 0;

            // Store current single symbol
            reading[0] = tmp;
            reading[1] = '\0';
            strcpy(input[count++], reading); 
        } 
        else {
            // Store double char symbol
            int next = fgetc(file);
            int doubleS = isDoubleSymbol(tmp, next);
            if(doubleS) {
                reading[0] = tmp;
                reading[1] = next;
                reading[2] = '\0';
                strcpy(input[count++], reading);
            } else {
                if(next != EOF) ungetc(next, file); 
                reading[0] = tmp;
                reading[1] = '\0';
                strcpy(input[count++], reading);
            }
        }
    }

    // Add last token if pending
    if (idx > 0) {
        reading[idx] = '\0';
        strcpy(input[count++], reading); 
    }

    fclose(file);

    // Analyze and print tokens
    Token tokens[500]; 
    lexicalAnalyzer(input, count, tokens); //store tokens 
    printLexemeTable(tokens, count, out);       //print

    return 0;
}

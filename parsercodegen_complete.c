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
#include <string.h>

#define outputFile "elf.txt"
#define MAX_SYMBOL_TABLE_SIZE 1000

// Defines all recognized symbols in PL/0 lexical analyzer
enum {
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
};

// Defines PM/0 opcodes 
enum {
    LIT = 1, // Literal push
    OPR = 2, // Operation code
    LOD = 3, // Load value to top of stack
    STO = 4, // Store top of stack
    CAL = 5, // Call procedure
    INC = 6, // Allocate n locals 
    JMP = 7, // Unconditional jump
    JPC = 8, // Conditional jump
    SYS = 9, // System call
};

// Defines sub-operation codes used with OPR
enum {
    OPR_RTN = 0, // Return from subroutine, not used 
    OPR_ADD = 1, // Addition
    OPR_SUB = 2, // Subtraction
    OPR_MUL = 3, // Multiplication
    OPR_DIV = 4, // Integer division
    OPR_EQL = 5, // Equality comparison
    OPR_NEQ = 6, // Inequality comparison
    OPR_LSS = 7, // Less-than comparison
    OPR_LEQ = 8, // Less-or-equal comparison
    OPR_GTR = 9, // Greater-than comparison
    OPR_GEQ = 10, // Greater-or-equal comparison
    OPR_EVEN = 11, // Even check 
};

// Token struct
typedef struct {
    int type; 
    char lexeme[50];
} Token; 

// Symbol table entry struct 
typedef struct {
    int kind; // kind = 1 const, kind = 2 var, kind = 3 proc
    char name[12];
    int val; 
    int level; // Lexical level
    int adr; // Assigned sequentially starting at 3 for vars
    int mark; // 0 = active; 1 = marked no longer usable 
} Symbol;

// Struct to hold PM/0 instruction
typedef struct {
    int op; 
    int l; 
    int m; 
} Instruction; 

// Print opcodes 
static const char * opcode(int op){
    switch (op) {
        case LIT:
            return "LIT";
        case OPR:
            return "OPR";
        case LOD:
            return "LOD";
        case STO:
            return "STO";
        case CAL:
            return "CAL";
        case INC:
            return "INC";
        case JMP:
            return "JMP";
        case JPC:
            return "JPC";
        case SYS:
            return "SYS";
        default:
            return "???";
    }
}

static Token tokens[2000];
static int numTokens = 0; 
static int curTokenIdx = 0; 

static Symbol symTable[MAX_SYMBOL_TABLE_SIZE];
static int symCounter = 0;
// Lexical level tracking and per-level variable addresses 
static int curLevel = 0; 
static int nextVarAdr[10] = {0};
static int mainCodeIdx = 0; 

// Code buffer
static Instruction text[10000];
static int cx = 0; // Curent line index

// Writes error message to elf.txt and terminal 
void die (const char *msg) {
    FILE *file = fopen(outputFile, "w");
    if (file){
        fprintf(file, "%s\n", msg);
        fclose(file);
    }
    fprintf(stderr, "%s\n", msg);
    exit(1);
}

// Emit one instruction and return its index 
static int emit(int op, int l, int m){
    if(cx >= (int)(sizeof(text)/sizeof(text[0]))){
        die("Error: code buffer overflow");
        return -1; 
    } else {
        text[cx].op = op; 
        text[cx].l = l; 
        text[cx].m = m; 
        return cx++; 
    }
}

// Symbol table helpers

// Mark all symbols as inactive at program end 
void mark(void){
    for (int i = 0; i < symCounter; i++){
        symTable[i].mark = 1; 
    }
}

// Mark all symbols at given lexical level as inactive
void markLevel(int level){
    for (int i = 0; i <symCounter; i++){
        if(symTable[i].level == level){
            symTable[i].mark = 1; 
        }
    }
}

// Lookup active symbol by name 
int lookup(const char *name){
    for (int i = symCounter - 1; i >= 0; i--){ // search from the end
        // Only returns symbols with active mark
        if (strcmp(symTable[i].name, name) == 0 && symTable[i].mark == 0){
            return i; 
        }
    }
    return -1; 
}

// Insert a constant, kind 1
void insertConstant(const char *name, int val){
    // No duplicates allowed 
    if (lookup(name) != -1){
        die("Error: symbol name has already been declared");
    }
    if (symCounter >= MAX_SYMBOL_TABLE_SIZE){
        die("Error: symbol table overflow");
    }
    symTable[symCounter].kind = 1; 
    strncpy(symTable[symCounter].name, name, sizeof(symTable[symCounter].name) - 1);
    symTable[symCounter].name[sizeof(symTable[symCounter].name)-1] = '\0';
    symTable[symCounter].val = val;
    symTable[symCounter].level = curLevel; 
    symTable[symCounter].adr = 0; 
    symTable[symCounter].mark = 0;
    symCounter++; 
}

// Insert a variable, kind 2
void insertVar(const char *name){
    // No duplicates allowed 
    if (lookup(name) != -1){
        die("Error: symbol name has already been declared");
    }
    if (symCounter >= MAX_SYMBOL_TABLE_SIZE){
        die("Error: symbol table overflow");
    }
    symTable[symCounter].kind = 2; 
    strncpy(symTable[symCounter].name, name, sizeof(symTable[symCounter].name) - 1);
    symTable[symCounter].name[sizeof(symTable[symCounter].name) - 1] = '\0';
    symTable[symCounter].val = 0; 
    symTable[symCounter].level = curLevel;

    if (nextVarAdr[curLevel] == 0){
        nextVarAdr[curLevel] = 3; 
    } 
    symTable[symCounter].adr = nextVarAdr[curLevel]++; // Assign and bump address
    symTable[symCounter].mark = 0; 
    symCounter++;
}

// Insert a procedure symbol, kind 3
void insertProcedure(const char *name){
    if (lookup(name) != -1){
        die("Error: symbol name has already been declared");
    }
    if (symCounter >= MAX_SYMBOL_TABLE_SIZE){
        die("Error: symbol table overflow");
    }
    symTable[symCounter].kind = 3; 
    strncpy(symTable[symCounter].name, name, sizeof(symTable[symCounter].name) - 1);
    symTable[symCounter].name[sizeof(symTable[symCounter].name) - 1] = '\0';
    symTable[symCounter].val = 0; 
    symTable[symCounter].level = curLevel; 
    symTable[symCounter].adr = 0; // Code address filled in later 
    symTable[symCounter].mark = 0; 
    symCounter++; 
}

// Token helpers 
static int token(void){
    if(curTokenIdx >= numTokens){
        return 0; 
    }
    return tokens[curTokenIdx].type; 
}

static char* curLexeme(void){
    if(curTokenIdx >= numTokens){
        return ""; 
    }
    return tokens[curTokenIdx].lexeme; 
}

static void nextToken(void){
    if (curTokenIdx < numTokens){
        curTokenIdx++; 
    }
}

// String to int for numeric token lexemes 
static int stringToInteger(const char* s){
    int v = 0; 
    for (const char* p = s; *p; p++){
        v = v * 10 + (*p - '0');
    }
    return v;
}

// Grammar 
void program(void);
void block(void);
void const_declaration(void); 
int var_declaration(void);
void procedure_declaration(void);
void statement(void);
void condition(void);
void expression(void); 
void term(void);
void factor(void);

// <program>  ::= <block> "."
void program(void) {
    curLevel = 0; 
    nextVarAdr[0] = 3; 

    int tmp = emit(JMP, 0, 0);
    block(); 

    if (token() != periodsym){
        die("Error: program must end with period");
    }
    nextToken();

    text[tmp].m = 3 * mainCodeIdx; 
    emit(SYS, 0, 3);
    mark();  // Mark all symbols as no longer usuable 
}

// <block> ::= <const-declaration> <var-declaration> <statement>
void block(void){
    nextVarAdr[curLevel] = 3; 
    const_declaration(); 
    int numVars = var_declaration(); // Return count of vars declared
    
    procedure_declaration();
    if(curLevel == 0){
        mainCodeIdx = cx;
    }

    emit(INC, 0, 3 + numVars); // Allocate AR base + locals 
    statement(); 
}

/* <const-declaration> ::= [ "const" <ident> "=" <number>
                           {"," <ident> "=" <number>} ";"] */
void const_declaration(void){
    if (token() == constsym){
        nextToken();
        if (token() != identsym){
            die("Error: const, var, read, procedure, and call keywords must be followed by identifier");
        }
        if (lookup(curLexeme()) != -1){
            die("Error: symbol name has already been declared");
        }
        char name[50]; 
        strncpy(name, curLexeme(), sizeof(name) - 1); 
        name[sizeof(name) - 1] = '\0'; 
        nextToken();
        if (token() != eqsym){
            die("Error: constants must be assigned with =");
        }
        nextToken();
        if (token() != numbersym){
            die("Error: constants must be assigned an integer value");
        }
        insertConstant(name, stringToInteger(curLexeme())); 
        nextToken(); 
        
        // Hnadle ", id = number" repetitions 
        while (token() == commasym){
            nextToken();
            if(token() != identsym){
                die("Error: const, var, read, procedure, and call keywords must be followed by identifier");
            }
            if(lookup(curLexeme()) != -1){
                die("Error: symbol name has already been declared");
            }
            strncpy(name, curLexeme(), sizeof(name) - 1); 
            name[sizeof(name) - 1]= '\0'; 
            nextToken();
            if (token() != eqsym){
                die("Error: constants must be assigned with =");
            }
            nextToken();
            if (token() != numbersym){
                die("Error: constants must be assigned an integer value"); 
            }
            insertConstant(name, stringToInteger(curLexeme()));
            nextToken(); 
        }
        if (token() != semicolonsym){
            die("Error: constant and variable declarations must be followed by a semicolon");
        }
        nextToken();
    }
}

// <var-declaration> ::= [ "var" <ident> {"," <ident>} ";"]
int var_declaration(void){
    int numVars = 0; 
    if (token() == varsym){
        nextToken(); 
        if(token() != identsym){
            die("Error: const, var, read, procedure, and call keywords must be followed by identifier");
        }
        if(lookup(curLexeme()) != -1){
            die("Error: symbol name has already been declared");
        }
        insertVar(curLexeme());
        numVars++; 
        nextToken();
        
        // Handle ", id, id, ..."
        while (token() == commasym){
            nextToken();
            if(token() != identsym){
                die("Error: const, var, read, procedure, and call keywords must be followed by identifier");
            }
            if(lookup(curLexeme()) != -1){
                die("Error: symbol name has already been declared");
            }
            insertVar(curLexeme());
            numVars++; 
            nextToken();
        }
        if (token() != semicolonsym){
            die("Error: constant and variable declarations must be followed by a semicolon");
        }
        nextToken();
    }
    return numVars; 
}

// <procedure-declaration> ::= { "procedure" <ident> ";" <block> ";" }
void procedure_declaration(void){
    while (token() == procsym){
        nextToken();
        if(token() != identsym){
            die("Error: const, var, read, procedure, and call keywords must be followed by identifier");
        }
        if (lookup(curLexeme()) != -1){
            die("Error: symbol name has already been declared");
        }

        char name[50];
        strncpy(name, curLexeme(), sizeof(name) - 1);
        name[sizeof(name) - 1] = '\0'; 
        nextToken();

        if (token() != semicolonsym){
            die("Error: procedure declaration must be followed by a semicolon");
        }
        nextToken();

        int procIdx = symCounter; 
        insertProcedure(name);

        // Word address of first instruction of procedure 
        symTable[procIdx].adr = 3 * cx; 

        int entryLine = cx; 
        int jmpIdx = emit(JMP, 0, 0);

        int savedLevel = curLevel; 
        curLevel = savedLevel + 1; 

        int bodyStartLine = cx; 
        block();

        curLevel = savedLevel; 
        
        if (token() != semicolonsym){
            die("Error: procedure declaration must be followed by a semicolon");
        }
        nextToken();
        // Procedure epilogue: return 
        emit(OPR, 0, OPR_RTN);

        text[jmpIdx].m = 3 * bodyStartLine;
        // Mark locals at inner level as inactive
        markLevel(savedLevel + 1);
    }
}

/*<statement> ::=
    [
        <ident> ":=" <expression>
    | "begin" <statement> { ";" <statement> } "end"
    | "if" <condition> "then" <statement> "fi"
    | "while" <condition> "do" <statement>
    | "read" <ident>
    | "write" <expression>
    | empty
    ]*/
void statement(void) {
    // Assignment 
    if (token() == identsym){
        int symIdx = lookup(curLexeme());
        if (symIdx == -1){
            die("Error: undeclared identifier");
        }
        if (symTable[symIdx].kind != 2){ // Must be a variable 
            die("Error: only variable values may be altered");   
        }
        nextToken();
        if (token() != becomessym){
            die("Error: assignment statements must use :=");
        }
        nextToken();
        expression(); 
        emit(STO, curLevel - symTable[symIdx].level, symTable[symIdx].adr);
        return; 
    } 

    // Call statement 
    if (token() == callsym){
        nextToken();
        if (token() != identsym){
            die("Error: const, var, read, procedure, and call keywords must be followed by identifier");
        }
        int symIdx = lookup(curLexeme());
        if (symIdx == -1){
            die("Error: undeclared identifier");
        }
        if (symTable[symIdx].kind != 3){
            die("Error: call statement may only target procedures");
        }
        emit(CAL, curLevel - symTable[symIdx].level, symTable[symIdx].adr);
        nextToken();
        return;
    }

    // Compound statement, begin ... end
    if (token() == beginsym){
        nextToken();
        statement(); 
        while (token() == semicolonsym){
            nextToken(); 
            statement();
        }
        if (token() != endsym){
            die("Error: begin must be followed by end");
        }
        nextToken();
        return; 
    } 

    // If-then-else-fi
    if (token() == ifsym){
        nextToken();
        condition();
        int jpcIdx = emit(JPC, 0, 0);
        if (token() != thensym){
            die("Error: if must be followed by then");
        }
        nextToken();
        statement(); // THEN
        // Require 'else' after THEN
        if (token() != elsesym){
            die("Error: if statement must include else clause");
        }
        nextToken();
        int jmpIdx = emit(JMP, 0, 0); // Jump over else after executing then 
        text[jpcIdx].m = 3 * cx; // Patch jpc
        statement(); // ELSE
        // Grammar uses 'fi' after ELSE 
        if (token() != fisym){
            die("Error: else must be followed by fi");
        }
        nextToken();
        
        // Patch jmp to jump after else 
        text[jmpIdx].m = 3 * cx;
        return;
    } 
    // While-do
    if (token() == whilesym){
        nextToken(); 
        int loopIdx = cx; // Loop start, instruction index
        condition(); 
        if (token() != dosym){
            die("Error: while must be followed by do");
        }
        nextToken();
        int jpcIdx = emit(JPC, 0, 0); // Exit if condition false
        statement(); // Loop body
        emit(JMP, 0, 3 * loopIdx); // Back edge to loop start
        text[jpcIdx].m = 3 * cx; // Patch exit target 
        return; 
    } 
    // Read id 
    if (token() == readsym){
        nextToken();
        if(token() != identsym){
            die("Error: const, var, read, procedure, and call keywords must be followed by identifier");
        }
        int symIdx = lookup(curLexeme());
        if (symIdx == -1){
            die("Error: undeclared identifier");
        }
        if(symTable[symIdx].kind != 2){
            die("Error: only variable values may be altered");
        }
        nextToken();
        emit(SYS, 0, 2); // Read int
        emit(STO, curLevel - symTable[symIdx].level, symTable[symIdx].adr); // Store into var
        return; 
    } 
    // Write expr
    if (token() == writesym) {
        nextToken();
        expression();
        emit(SYS, 0, 1); // write top of stack 
        return; 
    } 
    
    // else --> epsilon, do nothing 
}

/*<condition> ::= "even" <expression>
              | <expression> <rel-op> <expression> */
void condition(void){
    if(token() == evensym){
        nextToken();
        expression();
        emit(OPR, 0, OPR_EVEN);
        return;
    } 
    // General relational condition 
    expression();
    if(token() == eqsym){
        nextToken();
        expression();
        emit(OPR, 0, OPR_EQL);
    } else if (token() == neqsym){
        nextToken();
        expression();
        emit(OPR, 0, OPR_NEQ);
    } else if (token() == lessym){
        nextToken();
        expression();
        emit(OPR, 0, OPR_LSS);
    } else if (token() == leqsym){
        nextToken();
        expression();
        emit(OPR, 0, OPR_LEQ);
    } else if (token() == gtrsym){
        nextToken();
        expression();
        emit(OPR, 0, OPR_GTR);
    } else if (token() == geqsym){
        nextToken();
        expression();
        emit(OPR, 0, OPR_GEQ);
    } else {
        die("Error: condition must contain comparison operator");
    }
}

// <expression> ::= <term> { ("+" | "-") <term> }
void expression(void){
    if (token() == minussym){
        nextToken();
        emit(LIT, 0, 0); // Implement NEG as 0 - TERM
        term(); 
        emit(OPR, 0, OPR_SUB);
        while (token() == plussym || token() == minussym){
            if(token() == plussym){
                nextToken();
                term();
                emit(OPR, 0, OPR_ADD);
            } else {
                nextToken();
                term();
                emit(OPR, 0, OPR_SUB);
            }
        }
    } else {
        // Optional unary '+'
        if (token() == plussym){
            nextToken();
        }
        term(); 
        while(token() == plussym || token() == minussym){
            if(token() == plussym){
                nextToken();
                term();
                emit(OPR, 0, OPR_ADD);
            } else {
                nextToken();
                term();
                emit(OPR, 0, OPR_SUB);
            }
        }
    }  
}

// <term> ::= <factor> { ("*" | "/" ) <factor> }
void term(void){
    factor();
    while (token() == multsym || token() == slashsym){
        int op = token();
        nextToken();
        factor();
        if(op == multsym){
            emit(OPR, 0, OPR_MUL);
        } else {
            emit(OPR, 0, OPR_DIV);
        }
    }
}

/* <factor> ::=
        <ident>
    | <number>
    | "(" <expression> ")"
<rel-op> ::= "=" | "<>" | "<" | "<=" | ">" | ">="
<number> ::= <digit> { <digit> }
<ident> ::= <letter> { <letter> | <digit> }
<digit> ::= "0" | "1" | "2" | "3" | "4" | "5" | "6" | "7" | "8" | "9"
<letter> ::= "a" | "b" | ... | "z" | "A" | "B" | ... | "Z"  */
void factor(void){
    if(token() == identsym){
        int symIdx = lookup(curLexeme());
        if (symIdx == -1){
            die("Error: undeclared identifier");
        }
        if(symTable[symIdx].kind == 1){
            emit(LIT, 0, symTable[symIdx].val); // Const value
        } else {
            emit(LOD, curLevel - symTable[symIdx].level, symTable[symIdx].adr); // Var address
        }
        nextToken();
    } else if (token() == numbersym){
        emit(LIT, 0, stringToInteger(curLexeme())); // Literal number 
        nextToken();
    } else if (token() == lparentsym){
        nextToken();
        expression();
        if (token() != rparentsym){
            die("Error: right parenthesis must follow left parenthesis");
        }
        nextToken();
    } else {
        die("Error: arithmetic equations must contain operands, parentheses, numbers, or symbols");
    }
}

int main(void){
    FILE *input = fopen("tokens.txt", "r");
    if (!input){
        die("Error: failed to open token list file");
    } 

    // Read token stream
    // Each token is an int, followed by lexeme for idents and numbers 
    while (1){
        int t; 
        if(fscanf(input, "%d", &t) != 1){
            break; 
        }
        tokens[numTokens].type = t; 
        if (t == identsym || t == numbersym){
            if(fscanf(input, "%49s", tokens[numTokens].lexeme) != 1){
                fclose(input);
                die("Error: malformed token list");
            }
        } else {
            tokens[numTokens].lexeme[0] = '\0';
        }
        numTokens++; 
        if(numTokens >= (int)(sizeof(tokens)/sizeof(tokens[0]))){
            fclose(input);
            die("Error: token buffer overflow");
        }
    }
    fclose(input);

    // If there's a lexical error reported by scanner, error out 
    for(int i = 0; i < numTokens; i++){
        if(tokens[i].type == skipsym){
            die("Error: Scanning error detected by lexer (skipsym present)");
        }
    }

    // Parse + generate PM/0 
    program();

    // Print assembly to terminal 
    printf("Assembly Code:\n\n");
    printf("Line OP  L M\n");
    for(int i = 0; i < cx; i++){
        printf("%-4d %-3s %d %d\n", i, opcode(text[i].op), text[i].l, text[i].m);
    }

    // Print symbol table 
    printf("\nSymbol Table:\n\n");
    printf("Kind | Name | Value | Level | Address | Mark\n");
    printf("---------------------------------------------------\n");
    for(int i = 0; i < symCounter; i++){
        printf("%4d |%6s |%6d |%6d |%8d |%6d\n", symTable[i].kind, symTable[i].name, symTable[i].val, symTable[i].level, symTable[i].adr, symTable[i].mark);
    }

    // Write raw PM/0 code 
    FILE *out = fopen(outputFile, "w");
    if (!out){
        die("Error: failed to write elf.txt");
    }
    for (int i = 0; i < cx; i++){
        fprintf(out, "%d %d %d\n", text[i].op, text[i].l, text[i].m);
    }
    fclose(out);

    return 0;
}
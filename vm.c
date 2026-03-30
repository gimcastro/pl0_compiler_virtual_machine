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

int pas[500] = {0}; // Process address space (two segments: text segment -code- grows downward; stack segment -data- begins below code grows downward as values are pushed)
int PC = 0;         // Program Counter (points to next instruction in text segment)
int BP = 0;         // Base Pointer (points to base of current activation record on the stack)
int SP = 0;         // Stack Pointer (points to top of stack; stack grows downward when values are pushed and upward when values are popped)


// Find base L levels down from the current activation record
int base (int BP, int L){
    int arb = BP;  // activation record base
    while (L > 0){
        arb = pas[arb]; // follow static link
        L--;
    }
    return arb;
}

void printStack(int op, int L, int M) {
    // Switch for OP Mnemonics
    switch (op) {
        case 1: printf("LIT"); break;
        case 2:
            switch (M) {
                case 0: 
                    printf("RTN"); break;
                case 1: 
                    printf("ADD"); break;
                case 2: 
                    printf("SUB"); break;
                case 3: 
                    printf("MUL"); break;
                case 4: 
                    printf("DIV"); break;
                case 5: 
                    printf("EQL"); break;
                case 6: 
                    printf("NEQ"); break;
                case 7: 
                    printf("LSS"); break;
                case 8: 
                    printf("LEQ"); break;
                case 9: 
                    printf("GTR"); break;
                case 10: 
                    printf("GEQ"); break;
                case 11: 
                    printf("EVEN"); break;
                default: 
                    printf("OPR"); break;
            }
            break;
        case 3: 
            printf("LOD"); break;
        case 4: 
            printf("STO"); break;
        case 5: 
            printf("CAL"); break;
        case 6: 
            printf("INC"); break;
        case 7: 
            printf("JMP"); break;
        case 8: 
            printf("JPC"); break;
        case 9: 
            printf("SYS"); break;
        default: 
            printf("???"); break;
    }

    printf(" %d %d %d %d %d", L, M, PC, BP, SP);

    int bases[32];
    int nBases = 0;
    int curBP = BP;
    while (curBP > 0 && curBP < 500 && nBases < 32) {
        bases[nBases++] = curBP;
        int next = pas[curBP];
        if (next <= 0 || next >= 500) break;
        curBP = next;
    }

    if (nBases == 0) {
        printf("\n");
        return;
    }

    int bottomBP = bases[nBases - 1];

    int isBase[500] = {0};
    for (int i = 0; i < nBases; ++i) {
        if (bases[i] >= 0 && bases[i] < 500) isBase[bases[i]] = 1;
    }

    for (int idx = bottomBP; idx >= SP; --idx) {
        if (idx != bottomBP && isBase[idx]) {
            printf(" |");
        }
        printf(" %d", pas[idx]);
    }

    printf("\n");
}


int main(int argc, char *argv[]){

    // Checks argument validity
    if (argc != 2){
        printf("Incorrect number of arguments.\n");
        return 1; 
    }

    // opens input file if not, display error
    FILE *fp = fopen(argv[1], "r");
    if (!fp){
        printf("Could not open input file.\n");
        return 1;
    }

    int i = 499; //Current idx 
    int lowest = 499; //Last M

    while (1) {
        int op, l, m;
        int r = fscanf(fp, "%d %d %d", &op, &l, &m);
        if (r == EOF) {
            break;
        }
        if (r != 3) {
            printf("Incorret Input\n");
            fclose(fp);
            return 1;
        }
        if (i - 2 < 0) {
            printf("Input too large\n");
            fclose(fp);
            return 1;
        }
        pas[i]   = op;  
        pas[i-1] = l;    
        pas[i-2] = m;   
        lowest = i - 2; // last M address

        i -= 3; // PC is decrement by 3 
    }
    fclose(fp);

    // Register initialization
    PC = 499; // Prior to first fetch
    SP = lowest; // Address of last M word loaded
    BP = SP - 1;

    // Initial print statemebts 
    printf("    L       M   PC  BP  SP  stack\n");
    printf("Initial values: %d %d %d\n", PC, BP, SP);
    
    // Fetch Cycle 
    int halt = 0;

    while (halt != 1)
    {
        int irOP = pas[PC]; 
        int irL = pas[PC -1];
        int irM = pas[PC -2];
        PC -= 3;

        switch(irOP){
            // LIT
            case 1: 
                SP -=  1; 
                pas[SP] = irM;
                break; 

            // OPR
            case 2:
                switch (irM){
                    // RTN
                    case 0:
                        SP = BP + 1;
                        BP = pas[SP - 2];
                        PC = pas[SP - 3];
                        break; 

                    // ADD
                    case 1:
                        pas[SP + 1] = pas[SP + 1] + pas[SP];
                        SP += 1;
                        break; 

                    // SUB
                    case 2:
                        pas[SP + 1] = pas[SP + 1] - pas[SP];
                        SP += 1;
                        break; 

                    // MUL
                    case 3:
                        pas[SP + 1] = pas[SP + 1] * pas[SP];
                        SP += 1;
                        break; 

                    // DIV
                    case 4:
                        pas[SP + 1] = pas[SP + 1] / pas[SP];
                        SP += 1;
                        break; 

                    // EQL
                    case 5:
                        pas[SP + 1] = (pas[SP + 1] == pas[SP]);
                        SP += 1;
                        break; 

                    // NEQ
                    case 6:
                        pas[SP + 1] = (pas[SP + 1] != pas[SP]);
                        SP += 1;
                        break; 

                    // LSS
                    case 7: 
                        pas[SP + 1] = (pas[SP + 1] < pas[SP]);
                        SP += 1;
                        break; 

                    // LEQ
                    case 8: 
                        pas[SP + 1] = (pas[SP + 1] <= pas[SP]);
                        SP += 1;
                        break; 

                    // GTR
                    case 9: 
                        pas[SP + 1] = (pas[SP + 1] > pas[SP]);
                        SP += 1;
                        break; 

                    // GEQ
                    case 10:
                        pas[SP + 1] = (pas[SP + 1] >= pas[SP]);
                        SP += 1;
                        break;

                    // EVEN
                    case 11:
                        pas[SP] = (pas[SP] % 2 == 0);
                        break;
                        
                    default:
                        break;
                }
                break;

            // LOD
            case 3:
                SP = SP - 1;
                pas[SP] = pas[base(BP, irL) - irM];
                break; 

            // STO
            case 4: 
                pas[base(BP, irL) - irM] = pas[SP];
                SP += 1;
                break; 

            // CAL
            case 5:
                pas[SP - 1] = base(BP, irL);
                pas[SP - 2] = BP;
                pas[SP - 3] = PC;
                BP = SP - 1;
                PC = 499 - irM;
                break;

            // INC 
            case 6: 
                SP = SP - irM;
                break;

            // JMP
            case 7: 
                PC = 499 - irM;
                break; 

            // JPC
            case 8:    
                if(pas[SP] == 0){
                    PC = 499 - irM;
                } 
                SP += 1;
                break; 

            // SYS
            case 9: 
                switch(irM){
                    // Output integer
                    case 1:
                        printf("Output result is: %d\n", pas[SP]);
                        SP += 1;
                        break; 

                    // Read integer
                    case 2:
                        SP -= 1;
                        printf("Please Enter an Integer: ");
                        if (scanf("%d", &pas[SP]) != 1)
                            return 1;
                        break; 

                    // Halt
                    case 3:
                        halt = 1;
                        break; 

                    default:
                        break;
                }
                break;
            
            default:
                break;
        }
    // Print current value for each instruction executed
    printStack(irOP, irL, irM);
    }

}

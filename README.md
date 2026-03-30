PL/0 Compiler with Virtual Machine (C)

This project implements a complete compiler for the PL/0 programming language, developed for a System Software course.

Features
	•	Lexical analyzer (scanner)
	•	Recursive-descent parser
	•	Code generator
	•	Stack-based virtual machine (PM/0)

Supports procedures, control flow (if-then-else, while), and scoped symbol tables.

Technologies
	•	C 

How to Run
gcc -O2 -std=c11 -o lex lex.c
gcc -O2 -std=c11 -o parser parsercodegen_complete.c
gcc -O2 -std=c11 -o vm vm.c

./lex input.txt
./parser
./vm elf.txt

Developed as part of COP3402 – System Software at UCF.

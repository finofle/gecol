
#include "stdio.h"
#include <map>
#include <string>
#include <cstring>
#include "GeCOL.h"

typedef size_t maxi;
typedef char byte;
#define load(loadreg, arg)\
			if (args[line][arg].as == BYTEV) {\
				reg[loadreg] = memory[getvalue(args[line][arg])];\
			}\
			if (args[line][arg].as == MAXV) {\
				reg[loadreg] = *((maxi*)(memory+getvalue(args[line][arg])));\
			}\
			if (args[line][arg].as == IMM || args[line][arg].as == BYTEIMM) {\
				reg[loadreg] = getvalue(args[line][arg]);\
			}\
			if (args[line][arg].as == REG && getvalue(args[line][arg]) != loadreg) {\
				reg[loadreg] = reg[getvalue(args[line][arg])];\
			}
#define movenoset(loadreg, arg)\
			if (args[line][arg].as == BYTEV) {\
				memory[getvalue(args[line][arg])] = reg[loadreg];\
			}\
			if (args[line][arg].as == MAXV) {\
				*((maxi*)(memory+getvalue(args[line][arg]))) = reg[loadreg];\
			}\
			if (args[line][arg].as == REG && getvalue(args[line][arg]) != loadreg) {\
				reg[getvalue(args[line][arg])] = reg[loadreg];\
			}
#define move(loadreg, arg)\
			if (reg[loadreg]&0xff) {\
				Flag &=~ FLAG_BYTEZERO_MASK;\
			} else {\
				Flag |= FLAG_BYTEZERO_MASK;\
			}\
			if (reg[loadreg]) {\
				Flag &=~ FLAG_ZERO_MASK;\
			} else {\
				Flag |= FLAG_ZERO_MASK;\
			}\
			movenoset(loadreg, arg);
#define decideloadreg(loadreg, a, b)\
			if (args[line][a].as == REG && args[line][b].as != REG) {\
				loadreg = getvalue(args[line][a]);\
			}\
			if (args[line][a].as != REG && args[line][b].as == REG) {\
				loadreg = getvalue(args[line][b]);\
			}
#define doubleloadreg(a,b)\
			int loadreg0 = 0;\
			int loadreg1 = 1;\
			if (args[line][a].as == REG) {\
				loadreg0 = getvalue(args[line][a]);\
			}\
			if (loadreg0 == 1) {\
				loadreg1 = 0;\
			}\
			if (args[line][b].as == REG) {\
				loadreg1 = getvalue(args[line][b]);\
			}\
			if (loadreg1 == loadreg0) {\
				loadreg1 = loadreg0+1;\
			}
#define immcheck(arg) \
			if (args[line][arg].as == IMM || args[line][arg].as == BYTEIMM) {\
				readonly_error(line);\
			}
const int MAX_I7ION_COUNT = 256;
const int MAX_I7ION_LENGTH = 64;
const int MAX_I7ION_ARG = 64;
const int STACK_START = 4096;
const int HomeI = 15;
const int StepI = 14;
const int SegmI = 13;
const int FlagI = 12;
const int ExtsI = 11;
const int RetvI = 10;
const int TptrI = 9;
const int TargI = 8;
const int ErrcI = 7;
const int IntcI = 6;
maxi reg[16];
maxi &Home = reg[HomeI];	//Home, ebp/rbp
maxi &Step = reg[StepI];	//Step,	esp/rsp
maxi &Segm = reg[SegmI];	//Segment
maxi &Flag = reg[FlagI];	//Flag
	const maxi FLAG_BYTECARRY_MASK = 0x1;
	const maxi FLAG_FLOW_MASK = 0x2;
	const maxi FLAG_BYTEZERO_MASK = 0x4;
	const maxi FLAG_ZERO_MASK = 0x8;
	const maxi FLAG_ERROR_MASK = 0x10;
maxi &Exts = reg[ExtsI];	//Extensions
maxi &Retv = reg[RetvI];	//Return Value
maxi &Tptr = reg[TptrI];	//Temp Pointer
maxi &Targ = reg[TargI];	//Temp Argument
maxi &Errc = reg[ErrcI];	//Error Code
	const maxi ERRC_DONE = 0;			//No error
	const maxi ERRC_STACKOVERFLOW = 1;	//Pushion made Stack Overflow
	const maxi ERRC_STACKUNDERFLOW = 2;	//Poption made Stack Underflow
	const maxi ERRC_DIV0 = 3;			//Divide 0
	const maxi ERRC_PAGEFAULT = 4;		//Page Fault
	const maxi ERRC_NOTSUPPORTED = 5;	//Bad Interrupt
maxi &Intc = reg[IntcI];	//Interrupt Code
byte memory[8192];

std::map<std::string, int> funcnames;
func functions[MAX_I7ION_COUNT];
char ins[MAX_I7ION_COUNT][MAX_I7ION_LENGTH];
std::string op[MAX_I7ION_COUNT];
std::string in;
obj args[MAX_I7ION_COUNT][MAX_I7ION_ARG];
std::string notstdtempargs[MAX_I7ION_ARG];
int argcounts[MAX_I7ION_COUNT];
std::map<std::string, int> labels;
std::map<std::string, obj> consts;
bool terminate = false;

maxi getvalue(obj o) {
	switch (o.type) {
	case IMM:
	case BYTEIMM:
		return o.code;
	case REG:
		return reg[o.code];
	case MAXV:
		return *((maxi*)(memory+o.code));
	case BYTEV:
		return memory[o.code];
	}
	return 0;
}
obj getobject(std::string in, int validlen) {
	obj arg;
	arg.type = prefixtotype(in[0]);
	if (arg.type==UNK && in[0]!='`') {
		fprintf(stderr,"SYNTAX ERROR: Value Prefix '%c' isn\'t supported\n",in[0]);
		return arg;
	}
	if (in[0]=='$') {
		//Decimal Imm
		arg.code = todec(in,validlen);
	} else if (in[0]=='#') {
		//Hexadecimal Imm
		arg.code = tohex(in,validlen);
	} else if (in[0]=='-') {
		//-Decimal Imm
		arg.code = -todec(in,validlen);
	} else if (in[0]=='_') {
		//-Hexadecimal Imm
		arg.code = -tohex(in,validlen);
	} else if (in[0]=='\'') {
		//Char Imm
		arg.code = in[1];
	} else if (in[0]=='\"') {
		//Char Imm
		arg.code = -in[1];
	} else if (in[0]=='`') {
		//Constant
		arg = consts[in.substr(1)];
	} else if (in[0]=='>') {
		//Label
		arg.code = labels[in.substr(1)];
	} else if (in[0]=='*') {
		//Maxi Value
		arg.code = tohex(in,validlen);
//	} else if (in[0]=='&') {
//		//Maxi Address
//		arg.type = MAXA;
//		arg.code = tohex(in,validlen);
	} else if (in[0]=='!') {
		//Byte Value
		arg.code = tohex(in,validlen);
//	} else if (in[0]=='?') {
//		//Byte Address
//		arg.type = BYTEA;
//		arg.code = tohex(in,validlen);
	} else if (in[0]=='@') {
		arg.code = tohex(in,validlen);
	} else if (in[0]=='%') {
		arg.code = todec(in,validlen)&0xff;
	} else if (in[0]=='^') {
		arg.code = tohex(in,validlen)&0xff;
	}
//	printf("%s -> OBJ %d\n",in.c_str(),arg.code);
	return arg;
}
void init_const() {
	consts["IntcI"].type = IMM;
	consts["IntcI"].code = IntcI;
	consts["IntcR"].type = REG;
	consts["IntcR"].code = IntcI;
	
	consts["ErrcI"].type = IMM;
	consts["ErrcI"].code = ErrcI;
	consts["ErrcR"].type = REG;
	consts["ErrcR"].code = ErrcI;
	
	consts["TargI"].type = IMM;
	consts["TargI"].code = TargI;
	consts["TargR"].type = REG;
	consts["TargR"].code = TargI;
	
	consts["TptrI"].type = IMM;
	consts["TptrI"].code = TptrI;
	consts["TptrR"].type = REG;
	consts["TptrR"].code = TptrI;

	consts["RetvI"].type = IMM;
	consts["RetvI"].code = RetvI;
	consts["RetvR"].type = REG;
	consts["RetvR"].code = RetvI;

	consts["ExtsI"].type = IMM;
	consts["ExtsI"].code = Exts;
	consts["ExtsR"].type = REG;
	consts["ExtsR"].code = Exts;
	
	consts["FlagI"].type = IMM;
	consts["FlagI"].code = FlagI;
	consts["FlagR"].type = REG;
	consts["FlagR"].code = FlagI;
	
	consts["StepI"].type = IMM;
	consts["StepI"].code = StepI;
	consts["StepR"].type = REG;
	consts["StepR"].code = StepI;
	
	consts["HomeI"].type = IMM;
	consts["HomeI"].code = HomeI;
	consts["HomeR"].type = REG;
	consts["HomeR"].code = HomeI;
}
void init_reg() {
	Home = STACK_START;
	Step = STACK_START;
}
void readonly_error(int line) {
	fprintf(stderr,"SYNTAX ERROR: Line %d: Trying to change Immediate Number\n",line);
}
void stackuf(int line, maxi least) {
	if (Step-STACK_START<least) {
		fprintf(stderr,"RUNTIME ERROR: Line %d: Due to incorrect POP, Stack Underflown\n",line,least);
		Errc = ERRC_STACKUNDERFLOW;
	}
}
bool div0(int line, maxi been) {
	if (been==0) {
		fprintf(stderr,"RUNTIME ERROR: Line %d: DIVIDE 0\n",line);
		Errc = ERRC_DIV0;
		return true;
	}
	return false;
}
void arg_not_enough(int line, std::string oper, int need, int actual) {
	fprintf(stderr,"SYNTAX ERROR: Line %d:"
		" Operator \"%s\" needs %d arguments,"
		" but given %d\n",line,oper.c_str(),need,actual);
}
void interrupt_not_supported(int line) {
	fprintf(stderr,"SYNTAX ERROR: Line %d:"
		" Interrupt %d not supported",line,Intc);
}
void execute(int &line, int argcnt) {
	if (op[line]=="GIVE") {
		if (argcnt>=2) {
			immcheck(0);
			if (args[line][1].as == REG && args[line][0].as == REG) {
				reg[getvalue(args[line][0])] = reg[getvalue(args[line][1])];
				return;
			}
			int loadreg = 0;
			decideloadreg(loadreg, 1, 0);
			load(loadreg, 1);
			move(loadreg, 0);
		} else {
			arg_not_enough(line, op[line], 2, argcnt);
		}
	} else if (op[line]=="ADD") {
		if (argcnt>=3) {
			immcheck(0);
			doubleloadreg(1,2);
			load(loadreg0, 1);
			load(loadreg1, 2);
			if (((((__uint128_t)reg[loadreg0])&(UINT64_MAX))+
				(((__uint128_t)reg[loadreg0])&(UINT64_MAX)))
				&(((__uint128_t)1)<<64)) {
				Flag |= FLAG_FLOW_MASK;
			} else {
				Flag &=~ FLAG_FLOW_MASK;
			}
			reg[loadreg0] += reg[loadreg1];
			if ((reg[loadreg0]) & 0x100) {
				Flag |= FLAG_BYTECARRY_MASK;
			} else {
				Flag &=~ FLAG_BYTECARRY_MASK;
			}
			move(loadreg0, 0);
		} else if (argcnt==2) {
			if (args[line][0].as == IMM) {
				readonly_error(line);
			}
			doubleloadreg(0,1);
			load(loadreg0, 0);
			load(loadreg1, 1);
			reg[loadreg0] += reg[loadreg1];
			move(loadreg0, 0);
		} else {
			arg_not_enough(line, op[line], 2, argcnt);
		}
	} else if (op[line]=="SUB") {
		if (argcnt>=3) {
			immcheck(0);
			doubleloadreg(1,2);
			load(loadreg0, 1);
			load(loadreg1, 2);
			if (reg[loadreg0] < reg[loadreg1]) {
				Flag |= FLAG_FLOW_MASK;
			} else {
				Flag &=~ FLAG_FLOW_MASK;
			}
			if ((reg[loadreg0] & 0xff) < (reg[loadreg1] & 0xff)) {
				Flag |= FLAG_BYTECARRY_MASK;
			} else {
				Flag &=~ FLAG_BYTECARRY_MASK;
			}
			reg[loadreg0] -= reg[loadreg1];
			move(loadreg0, 0);
		} else if (argcnt==2) {
			immcheck(0);
			doubleloadreg(0,1);
			load(loadreg0, 0);
			load(loadreg1, 1);
			if (reg[loadreg0] < reg[loadreg1]) {
				Flag |= FLAG_FLOW_MASK;
			} else {
				Flag &=~ FLAG_FLOW_MASK;
			}
			if ((reg[loadreg0] & 0xff) < (reg[loadreg1] & 0xff)) {
				Flag |= FLAG_BYTECARRY_MASK;
			} else {
				Flag &=~ FLAG_BYTECARRY_MASK;
			}
			reg[loadreg0] -= reg[loadreg1];
			move(loadreg0, 0);
		} else {
			arg_not_enough(line, op[line], 2, argcnt);
		}
	} else if (op[line]=="DIV") {
		if (argcnt>=4) {
			immcheck(0);
			immcheck(3);
			doubleloadreg(1,2);
			load(loadreg0, 1);
			load(loadreg1, 2);
			if (div0(line, reg[loadreg1])) {
				return;
			}
			Exts = reg[loadreg0] % reg[loadreg1];
			reg[loadreg0] /= reg[loadreg1];
			move(loadreg0, 0);
			movenoset(ExtsI, 3);
		} else if (argcnt==3) {
			immcheck(0);
			doubleloadreg(1,2);
			load(loadreg0, 1);
			load(loadreg1, 2);
			if (div0(line, reg[loadreg1])) {
				return;
			}
			Exts = reg[loadreg0] % reg[loadreg1];
			reg[loadreg0] /= reg[loadreg1];
			move(loadreg0, 0);
		} else if (argcnt==2) {
			immcheck(0);
			doubleloadreg(0,1);
			load(loadreg0, 0);
			load(loadreg1, 1);
			if (div0(line, reg[loadreg1])) {
				return;
			}
			Exts = reg[loadreg0] % reg[loadreg1];
			reg[loadreg0] /= reg[loadreg1];
			move(loadreg0, 0);
		} else {
			arg_not_enough(line, op[line], 2, argcnt);
		}
	} else if (op[line]=="MULT") {
		if (argcnt>=4) {
			immcheck(0);
			immcheck(3);
			doubleloadreg(1,2);
			load(loadreg0, 1);
			load(loadreg1, 2);
			Exts = ((((__uint128_t)reg[loadreg0])&(UINT64_MAX)) *
					((((__uint128_t)reg[loadreg1])&(UINT64_MAX))) >> 64);
			reg[loadreg0] *= reg[loadreg1];
			move(loadreg0, 0);
			movenoset(ExtsI, 3);
		} else if (argcnt==3) {
			immcheck(0);
			doubleloadreg(1,2);
			load(loadreg0, 1);
			load(loadreg1, 2);
			Exts = (((__uint128_t)reg[loadreg0]) * ((__uint128_t)reg[loadreg1]) >> 64);
			reg[loadreg0] *= reg[loadreg1];
			move(loadreg0, 0);
		} else if (argcnt==2) {
			if (args[line][0].as == IMM) {
				readonly_error(line);
			}
			doubleloadreg(0,1);
			load(loadreg0, 0);
			load(loadreg1, 1);
			Exts = (((__uint128_t)reg[loadreg0]) * ((__uint128_t)reg[loadreg1]) >> 64);
			reg[loadreg0] *= reg[loadreg1];
			move(loadreg0, 0);
		} else {
			arg_not_enough(line, op[line], 2, argcnt);
		}
	} else if (op[line]=="INC") {
		if (argcnt>=1) {
			immcheck(0);
			int loadreg = 0;
			load(loadreg, 0);
			if (reg[loadreg]+1) {
				Flag &=~ FLAG_FLOW_MASK;
			} else {
				Flag |= FLAG_FLOW_MASK;
			}
			if ((reg[loadreg]+1)&0xff) {
				Flag &=~ FLAG_BYTECARRY_MASK;
			} else {
				Flag |= FLAG_BYTECARRY_MASK;
			}
			reg[loadreg]++;
			move(loadreg, 0);
		} else {
			arg_not_enough(line, op[line], 1, argcnt);
		}
	} else if (op[line]=="DEC") {
		if (argcnt>=1) {
			immcheck(0);
			int loadreg = 0;
			load(loadreg, 0);
			if (reg[loadreg]) {
				Flag &=~ FLAG_FLOW_MASK;
			} else {
				Flag |= FLAG_FLOW_MASK;
			}
			if (reg[loadreg]&0xff) {
				Flag &=~ FLAG_BYTECARRY_MASK;
			} else {
				Flag |= FLAG_BYTECARRY_MASK;
			}
			reg[loadreg]--;
			move(loadreg, 0);
		} else {
			arg_not_enough(line, op[line], 1, argcnt);
		}
	} else if (op[line]=="FLIP") {
		if (argcnt>=1) {
			immcheck(0);
			int loadreg = 0;
			load(loadreg, 0);
			reg[loadreg] = ~reg[loadreg];
			move(loadreg, 0);
		} else {
			arg_not_enough(line, op[line], 1, argcnt);
		}
	} else if (op[line]=="JUMP") {
		int loadreg = 0;
		load(loadreg, 0);
		line = reg[loadreg]-1;
//		printf("To Line %d\n",reg[loadreg]);
		return;
	} else if (op[line]=="JUMP0") {
		if (Flag & FLAG_ZERO_MASK) {
			int loadreg = 0;
			load(loadreg, 0);
			line = reg[loadreg]-1;
		}
		
//		printf("To Line %d\n",reg[loadreg]);
		return;
	} else if (op[line]=="JUMPN0") {
		if (!(Flag & FLAG_ZERO_MASK)) {
			int loadreg = 0;
			load(loadreg, 0);
			line = reg[loadreg]-1;
		}
		
//		printf("To Line %d\n",reg[loadreg]);
		return;
	} else if (op[line]=="JUMPB0") {
		if (Flag & FLAG_BYTEZERO_MASK) {
			int loadreg = 0;
			load(loadreg, 0);
			line = reg[loadreg]-1;
		}
		
//		printf("To Line %d\n",reg[loadreg]);
		return;
	} else if (op[line]=="JUMPBN0") {
		if (!(Flag & FLAG_BYTEZERO_MASK)) {
			int loadreg = 0;
			load(loadreg, 0);
			line = reg[loadreg]-1;
		}
		
//		printf("To Line %d\n",reg[loadreg]);
		return;
	} else if (op[line]=="JUMPBC") {
		if (Flag & FLAG_BYTECARRY_MASK) {
			int loadreg = 0;
			load(loadreg, 0);
			line = reg[loadreg]-1;
		}
		
//		printf("To Line %d\n",reg[loadreg]);
		return;
	} else if (op[line]=="JUMPF") {
		if (Flag & FLAG_FLOW_MASK) {
			int loadreg = 0;
			load(loadreg, 0);
			line = reg[loadreg]-1;
		}
		
//		printf("To Line %d\n",reg[loadreg]);
		return;
	} else if (op[line]=="PUSH") {
		if (argcnt>=1) {
			int loadreg = 0;
			load(loadreg, 0);
			switch (args[line][0].type) {
			case MAXV:
			case REG:
			case IMM:
				Step += 8;
				*((maxi*)(memory+Step)) = reg[loadreg];
				break;
			case BYTEV:
			case BYTEIMM:
				Step ++;
				memory[Step] = reg[loadreg];
				break;
			default:
				break;
			}
		}
//		printf("Pushed %d\tStep==%d\n",memory[Step],Step);
		return;
	} else if (op[line]=="POP") {
		if (argcnt>=1) {
			immcheck(0);
			move(Step, 0);
			switch (args[line][0].type) {
			case MAXV:
			case REG:
				stackuf(line,8);
				Step -= 8;
				break;
			case BYTEV:
				stackuf(line,1);
				Step --;
				break;
			default:
				break;
			}
		}
		return;
	} else if (op[line]=="POPBYTE") {
		move(Step, 0);
		stackuf(line, 1);
		Step --;
		return;
	} else if (op[line]=="POPMAX") {
		move(Step, 0);
		stackuf(line, 8);
		Step -= 8;
		return;
	} else if (op[line]=="POPLOT") {
		int loadreg = 0;
		load(loadreg, 0);
		Step -= reg[loadreg];
		return;
	} else if (op[line]=="CALL") {
		//PUSH THIS LINE
		Step += 8;
		*((maxi*)(memory+Step)) = line;
//		printf("Call Backups Line %d\tStep==%d\n",line,Step);
		//JUMP
		int loadreg = 0;
		load(loadreg, 0);
		line = reg[loadreg]-1;
		return;
	} else if (op[line]=="RET") {
		if (argcnt>=1) {
			int loadreg = 0;
			load(loadreg, 0);
			Retv = reg[loadreg];
		}
		if (Step-STACK_START<8) {
			terminate = true;
			return;
		}
		//BACK TO CALLER
		line = *((maxi*)(memory+Step));
//		printf("Return To Line %d\n",line);
		Step -= 8;
		return;
	} else if (op[line]=="STALLOC") {
		//BACKUP HOME
		Step += 8;
		*((maxi*)(memory+Step)) = Home;
//		printf("Backup Home %d\tStep==%d\n",Home,Step);
		//HOME TO STEP
		Home = Step;
		//ALLOC
		int loadreg = 0;
		load(loadreg, 0);
		Step += reg[loadreg];
		return;
	} else if (op[line]=="STFREE") {
		//FREE AND BACK HOME
		Step = Home;
		//LOAD AND POP BACKUP HOME
		Home = *((maxi*)(memory+Step));
		Step -= 8;
//		printf("Load Home %d\tStep==%d\n",Home,Step);
		return;
	} else if (op[line]=="VAR") {
		int loadreg = 0;
		load(loadreg, 0);
		Tptr = Home+8+reg[loadreg];
		if (argcnt>=2) {
			immcheck(1);
			move(TptrI, 1); //Tptr
		}
		return;
	} else if (op[line]=="ARG") {
		int loadreg = 0;
		load(loadreg, 0);
		Targ = Home-16-reg[loadreg];
		if (argcnt>=2) {
			immcheck(1);
			move(TargI, 1); //Targ
		}
		return;
	} else if (op[line]=="GETCHAR") {
		Retv = getchar();
		if (argcnt>=1) {
			immcheck(0);
			move(RetvI, 0); //Retv
		}
	} else if (op[line]=="PUTCHAR") {
		int loadreg = 0;
		load(loadreg, 0);
//printf("LOADREG %d -> %d %d\n",args[line][0].code,loadreg,reg[loadreg]);
		putchar(reg[loadreg]);
	} else if (op[line]=="INTERR") {
		interrupt_not_supported(line);
	} else if (op[line]=="") {
	} else {
		fprintf(stderr,"SYNTAX ERROR: Line %d:"
			" Operator \"%s\" isn\'t"
			" supported\n",line, op[line].c_str());
	}
}
int main() {
	printf("Interpreter for\n");
	printf("GeCOL 0.3\n");
	printf("Copyright 2025 Finofle, All rights reserved.\n");
	printf("End-User License Agreement:\n");
	printf("Not allow the author piration.\n");
	printf("Not care the modification.\n");
	printf("Not response if any users' malicious code damaged others' devices.\n");
	printf("Not acknowledge that this infringed any patents registered after 2025/08/05.\n");
	printf("---------------------\n");
	
	init_const();
	init_reg();
	int row = 0, col = 0;
	bool comm = false;
	
	InputI7ions:
		char ch = getchar();
	if (feof(stdin)) goto InputI7ionsEND;
		ins[row][col] = ch;
		if (ch==';') {
			ins[row][col] = '\0';
			comm = true;
		}
		if (ch=='\n') {
			ins[row][col] = '\0';
			row ++;
			col = 0;
			comm = false;
			
		} else if (ch==':' &&! comm) {
			ins[row][col] = '\0';
			labels[ins[row]] = row;
//			ins[row][col] = ':';
			col = 0;
		} else {
			col++;
		}
	goto InputI7ions;
	InputI7ionsEND: ins[row][col] = '\n';
	
	//Macros
	std::string macro = "";
//	std::string cont = "";
		int argcnt = 0;
		int validlen = 0;
//		int macroline = 0;
	for (int reader=0;reader<=row;reader++) {
		//WIP... Macro & Functions
		int len = strlen(ins[reader]);
//		bool macrocontentmode = false;
		for (int i=0;i<=len;i++) {
			if (ins[reader][i]<=' ') {
				if (validlen) {
					if (argcnt>=2) {
						consts[macro] = getobject(in, validlen);
//						printf("%s -> %s\n",macro.c_str(),in.c_str());
						ins[reader][0] = '\0';
						
						validlen = 0;
						macro = "";
						in = "";
						argcnt = 0;
//						macrocontentmode = false;
						goto SKIPLINE;
//						if (in=="ENDDEF"){
//						} else {
//							cont += in;
//							cont += ' ';
//						}
					} else if (argcnt==1){
						macro = in;
//						macrocontentmode = true;
					} else if (in!="DEFINE"){
						goto SKIPLINE;
					}
					argcnt++;
					in = "";
				}
				validlen = 0;
			} else {
				in += ins[reader][i];
				validlen++;
//				printf("input %s\n",in.c_str());
			}
		}
//		argcounts[reader] = argcnt - 1;
//		cont += '\n';
		SKIPLINE:;
//		printf("MACRO %s\n",ins[reader]);
	}
	in="";
	//Objects
	for (int reader=0;reader<=row;reader++) {
		printf("%s\n",ins[reader]);
		int len = strlen(ins[reader]);
		int argcnt = 0;
		int validlen = 0;
		int macroline = 0;
		for (int i=0;i<=len;i++) {
			if (ins[reader][i]<=' ') {
				if (validlen) {
					if (argcnt) {
						args[reader][argcnt-1] = getobject(in.substr(1), validlen-1);
						args[reader][argcnt-1].as = prefixtotype(in[0]);
						if (args[reader][argcnt-1].as==UNK) {
							fprintf(stderr,"SYNTAX ERROR: Usage Prefix '%c' isn\'t supported\n",in[0]);
						}
					} else {
						op[reader] = in;
					}
					argcnt++;
					in = "";
				}
				validlen = 0;
			} else {
				in += ins[reader][i];
				validlen++;
//				printf("input %s\n",in.c_str());
			}
		}
		argcounts[reader] = argcnt - 1;
	}
	printf("Total %d lines\n",row);
	printf("Start from line %d\nLabels:\n", labels["start"]);
	for (auto l:labels) {
		printf("%s (Line %d)\n",l.first.c_str(),(int)(l.second));
	}
	printf("---------------------\n");
//	printf("EXECUTION LOG\n");
	
	int reader = labels["start"];
	while (reader<=row) {
		execute(reader, argcounts[reader]);
		if (terminate) {
		printf("\n---------------------\n");
		printf("RETURNED");
			break;
		}
		reader++;
	}
	
	printf("\n---------------------\n");
	printf("INSTRUCTING COMPLETE!\n");
	printf("Reg0 %016llx Reg1 %016llx Reg2 %016llx Reg3 %016llx\n",reg[0],reg[1],reg[2],reg[3]);
	printf("Reg4 %016llx Reg5 %016llx Reg6 %016llx Intc %016llx\n",reg[4],reg[5],reg[6],reg[7]);
	printf("Errc %016llx Targ %016llx Tptr %016llx Retv %016llx\n",reg[8],reg[9],reg[10],reg[11]);
	printf("Exts %016llx Flag %016llx Step %016llx Home %016llx\n",reg[12],reg[13],reg[14],reg[15]);
	
	printf("---------------------\n");
	printf("HEX MEMORY EXPLORER\n");
	printf("THE NEXT IS DECIMAL\n");
	int address;
	while (scanf("%x",&address)!=EOF) {
		printf("* %016llx ! %02hhx\n",*((maxi*)(memory+address)),memory[address]&0xff);
	}
	printf("---------------------\n");
	printf("DEC MEMORY EXPLORER\n");
	printf("THE NEXT IS TO QUIT\n");
	while (scanf("%d",&address)!=EOF) {
		printf("* %19llu ! %3hhu\n",*((maxi*)(memory+address)),memory[address]&0xff);
	}
	printf("NOW QUITTING...\n");
	return 0;
}

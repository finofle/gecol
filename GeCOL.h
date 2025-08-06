
typedef size_t maxi;
typedef char byte;
struct func {
	int argc;	//
	int capt;	//Stack Move
	int line;
};

enum obj_type {
	MAXV, //*1
//	MAXA, //&1
	BYTEV, //!1
//	BYTEA, //?1
	REG, //@1
	IMM, //$1,#1,>label
	BYTEIMM, //%1,^1
//	NAME //FUNC ME $2 $3 DO
	UNK
};
struct obj {
	obj_type type;
	obj_type as;
//	union {
		maxi code;
//		std::string name;
//	};
};

maxi todec(std::string s, int len) {
	maxi dec = 0;
	for (int i=1;i<len;i++) {
		dec = 10*dec + (s[i] - '0');
	}
//	printf("%s -> %d\n",s.c_str(),dec);
	return dec;
}
maxi tohex(std::string s, int len) {
	maxi hex = 0;
	for (int i=1;i<len;i++) {
		hex *= 16;
		if (s[i]>='0' && s[i]<='9') {
			hex += s[i] - '0';
		}
		if (s[i]>='A' && s[i]<='F') {
			hex += s[i] - 'A' + 10;
		}
		if (s[i]>='a' && s[i]<='f') {
			hex += s[i] - 'a' + 10;
		}
	}
	return hex;
}
obj_type prefixtotype(char c) {
	switch (c) {
	case '$':
	case '#':
	case '-':
	case '_':
	case '>':
	case '\'':
	case '\"':
		return IMM;
	case '%':
	case '^':
		return BYTEIMM;
	case '@':
		return REG;
	case '*':
		return MAXV;
	case '!':
		return BYTEV;
	case '`':
		return UNK;
	}
	return UNK;
}

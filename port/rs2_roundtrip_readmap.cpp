// ReadMapVector / SaveMapVector for rs2_roundtrip (#54).
// Vendored from CProfilePlugin.cpp (layout I/O only; no profile render).

#include "stdafx.h"

#include "port/rs2_float.h"

char *ReadMapVector(
	char *str,
	char *pref,
	vector<float> &mapv
){
	char *eee, *tmp;
	if(tmp = Assignment(str, pref)){
		str = tmp;
		do{
			if(mapv.size() && !(str = Character2(eee = str, ','))) throw CSynErr(eee);
			float texv;
			if(!(str = ConstFloat(eee = str, &texv))) throw CSynErr(eee);
			mapv.push_back(texv);
		} while(!(tmp = Character2(str, ';')));
		str = tmp;
	}
	return str;
}

void SaveMapVector(
	FILE *df,
	char *pref,
	vector<float> &mapv
){
	if(!mapv.size()) return;
	fprintf(df, pref);
	int i;
	for(i = 0; i<mapv.size(); i++) fprintf(df, i ? ", " RS2_FLOAT_FMT : RS2_FLOAT_FMT, mapv[i]);
	fprintf(df, ";\n");
}

#pragma once
// interne testovacie obvody - pouzivaju ich iba automaticke testy (--test), v programe sa nezobrazuju
struct Example { const wchar_t* name; const char* data; };
extern const Example kExamples[];
extern const int kNumExamples;

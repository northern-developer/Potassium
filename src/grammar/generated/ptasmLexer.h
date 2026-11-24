
// Generated from src/grammar/ptasm.g4 by ANTLR 4.13.2

#pragma once


#include "antlr4-runtime.h"




class  ptasmLexer : public antlr4::Lexer {
public:
  enum {
    T__0 = 1, T__1 = 2, T__2 = 3, T__3 = 4, T__4 = 5, T__5 = 6, T__6 = 7, 
    T__7 = 8, T__8 = 9, T__9 = 10, T__10 = 11, T__11 = 12, T__12 = 13, T__13 = 14, 
    T__14 = 15, T__15 = 16, T__16 = 17, T__17 = 18, T__18 = 19, T__19 = 20, 
    T__20 = 21, T__21 = 22, T__22 = 23, T__23 = 24, T__24 = 25, T__25 = 26, 
    T__26 = 27, T__27 = 28, T__28 = 29, T__29 = 30, ORG = 31, EQU = 32, 
    SET = 33, GLOBAL = 34, ALIGN = 35, EXTERN = 36, SECTION = 37, TEXT = 38, 
    DATA = 39, BSS = 40, SPACE = 41, PTR = 42, PC = 43, DATA_BYTE = 44, 
    DATA_STRING = 45, DATA_STRINGZ = 46, DATA_WORD = 47, DATA_SHORT = 48, 
    DATA_LONG = 49, DATA_QUAD = 50, DATA_ADDR = 51, SECTION_NAME = 52, REG = 53, 
    NAME = 54, LABEL_REF = 55, NUMBER = 56, BYTE = 57, HEX = 58, COMMENT = 59, 
    STRING = 60, EOL = 61, WS = 62
  };

  explicit ptasmLexer(antlr4::CharStream *input);

  ~ptasmLexer() override;


  std::string getGrammarFileName() const override;

  const std::vector<std::string>& getRuleNames() const override;

  const std::vector<std::string>& getChannelNames() const override;

  const std::vector<std::string>& getModeNames() const override;

  const antlr4::dfa::Vocabulary& getVocabulary() const override;

  antlr4::atn::SerializedATNView getSerializedATN() const override;

  const antlr4::atn::ATN& getATN() const override;

  // By default the static state used to implement the lexer is lazily initialized during the first
  // call to the constructor. You can call this function if you wish to initialize the static state
  // ahead of time.
  static void initialize();

private:

  // Individual action functions triggered by action() above.

  // Individual semantic predicate functions triggered by sempred() above.

};



// Generated from src/grammar/ptasm.g4 by ANTLR 4.13.2

#pragma once


#include "antlr4-runtime.h"




class  ptasmParser : public antlr4::Parser {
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

  enum {
    RuleIntelProg = 0, RuleAttProg = 1, RuleIntelLine = 2, RuleAttLine = 3, 
    RuleIntelLastLine = 4, RuleAttLastLine = 5, RuleInstruction = 6, RuleAttInstruction = 7, 
    RuleDirective = 8, RuleSectionName = 9, RuleSectionWord = 10, RuleDottedDirective = 11, 
    RuleDirectiveArgs = 12, RuleDirectiveArg = 13, RuleLabel = 14, RuleOperandList = 15, 
    RuleOperand = 16, RuleBaseMemory = 17, RuleMemory = 18, RuleMemoryIndirect = 19, 
    RuleAddress = 20, RuleAddressTerm = 21, RuleAddressFormula = 22, RuleNameSuffix = 23, 
    RuleScaledTerm = 24, RuleValue = 25, RuleSuffixPart = 26, RuleAddressPart = 27, 
    RuleRegisterTerm = 28, RuleExpression = 29, RuleAttOperandList = 30, 
    RuleAttOperand = 31, RuleAttDisplacement = 32, RuleAttReg = 33, RuleAttRegister = 34, 
    RuleAttRegisterIndirect = 35, RuleAttImmediate = 36, RuleAttIndexed = 37, 
    RuleAttScaledIndex = 38, RuleAttIndirectTarget = 39, RuleString_ = 40, 
    RuleName = 41, RuleNumber = 42, RuleMnemonic = 43, RuleDataDirective = 44, 
    RuleExpressionList = 45
  };

  explicit ptasmParser(antlr4::TokenStream *input);

  ptasmParser(antlr4::TokenStream *input, const antlr4::atn::ParserATNSimulatorOptions &options);

  ~ptasmParser() override;

  std::string getGrammarFileName() const override;

  const antlr4::atn::ATN& getATN() const override;

  const std::vector<std::string>& getRuleNames() const override;

  const antlr4::dfa::Vocabulary& getVocabulary() const override;

  antlr4::atn::SerializedATNView getSerializedATN() const override;


  class IntelProgContext;
  class AttProgContext;
  class IntelLineContext;
  class AttLineContext;
  class IntelLastLineContext;
  class AttLastLineContext;
  class InstructionContext;
  class AttInstructionContext;
  class DirectiveContext;
  class SectionNameContext;
  class SectionWordContext;
  class DottedDirectiveContext;
  class DirectiveArgsContext;
  class DirectiveArgContext;
  class LabelContext;
  class OperandListContext;
  class OperandContext;
  class BaseMemoryContext;
  class MemoryContext;
  class MemoryIndirectContext;
  class AddressContext;
  class AddressTermContext;
  class AddressFormulaContext;
  class NameSuffixContext;
  class ScaledTermContext;
  class ValueContext;
  class SuffixPartContext;
  class AddressPartContext;
  class RegisterTermContext;
  class ExpressionContext;
  class AttOperandListContext;
  class AttOperandContext;
  class AttDisplacementContext;
  class AttRegContext;
  class AttRegisterContext;
  class AttRegisterIndirectContext;
  class AttImmediateContext;
  class AttIndexedContext;
  class AttScaledIndexContext;
  class AttIndirectTargetContext;
  class String_Context;
  class NameContext;
  class NumberContext;
  class MnemonicContext;
  class DataDirectiveContext;
  class ExpressionListContext; 

  class  IntelProgContext : public antlr4::ParserRuleContext {
  public:
    IntelProgContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *EOF();
    std::vector<IntelLineContext *> intelLine();
    IntelLineContext* intelLine(size_t i);
    IntelLastLineContext *intelLastLine();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  IntelProgContext* intelProg();

  class  AttProgContext : public antlr4::ParserRuleContext {
  public:
    AttProgContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *EOF();
    std::vector<AttLineContext *> attLine();
    AttLineContext* attLine(size_t i);
    AttLastLineContext *attLastLine();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AttProgContext* attProg();

  class  IntelLineContext : public antlr4::ParserRuleContext {
  public:
    IntelLineContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *EOL();
    InstructionContext *instruction();
    DirectiveContext *directive();
    DataDirectiveContext *dataDirective();
    LabelContext *label();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);
    antlr4::tree::TerminalNode *COMMENT();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  IntelLineContext* intelLine();

  class  AttLineContext : public antlr4::ParserRuleContext {
  public:
    AttLineContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *EOL();
    AttInstructionContext *attInstruction();
    DirectiveContext *directive();
    DataDirectiveContext *dataDirective();
    LabelContext *label();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);
    antlr4::tree::TerminalNode *COMMENT();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AttLineContext* attLine();

  class  IntelLastLineContext : public antlr4::ParserRuleContext {
  public:
    IntelLastLineContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    InstructionContext *instruction();
    DirectiveContext *directive();
    DataDirectiveContext *dataDirective();
    LabelContext *label();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);
    antlr4::tree::TerminalNode *COMMENT();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  IntelLastLineContext* intelLastLine();

  class  AttLastLineContext : public antlr4::ParserRuleContext {
  public:
    AttLastLineContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    AttInstructionContext *attInstruction();
    DirectiveContext *directive();
    DataDirectiveContext *dataDirective();
    LabelContext *label();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);
    antlr4::tree::TerminalNode *COMMENT();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AttLastLineContext* attLastLine();

  class  InstructionContext : public antlr4::ParserRuleContext {
  public:
    InstructionContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    MnemonicContext *mnemonic();
    OperandListContext *operandList();
    LabelContext *label();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  InstructionContext* instruction();

  class  AttInstructionContext : public antlr4::ParserRuleContext {
  public:
    AttInstructionContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    MnemonicContext *mnemonic();
    AttOperandListContext *attOperandList();
    LabelContext *label();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AttInstructionContext* attInstruction();

  class  DirectiveContext : public antlr4::ParserRuleContext {
  public:
    DirectiveContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    NameContext *name();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);
    antlr4::tree::TerminalNode *EQU();
    ExpressionContext *expression();
    antlr4::tree::TerminalNode *SET();
    antlr4::tree::TerminalNode *ORG();
    antlr4::tree::TerminalNode *GLOBAL();
    antlr4::tree::TerminalNode *ALIGN();
    antlr4::tree::TerminalNode *EXTERN();
    antlr4::tree::TerminalNode *SECTION();
    SectionNameContext *sectionName();
    DirectiveArgsContext *directiveArgs();
    antlr4::tree::TerminalNode *TEXT();
    antlr4::tree::TerminalNode *DATA();
    antlr4::tree::TerminalNode *BSS();
    DottedDirectiveContext *dottedDirective();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  DirectiveContext* directive();

  class  SectionNameContext : public antlr4::ParserRuleContext {
  public:
    SectionNameContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    std::vector<SectionWordContext *> sectionWord();
    SectionWordContext* sectionWord(size_t i);
    antlr4::tree::TerminalNode *STRING();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  SectionNameContext* sectionName();

  class  SectionWordContext : public antlr4::ParserRuleContext {
  public:
    SectionWordContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    NameContext *name();
    antlr4::tree::TerminalNode *TEXT();
    antlr4::tree::TerminalNode *DATA();
    antlr4::tree::TerminalNode *BSS();
    antlr4::tree::TerminalNode *NUMBER();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  SectionWordContext* sectionWord();

  class  DottedDirectiveContext : public antlr4::ParserRuleContext {
  public:
    DottedDirectiveContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *SECTION_NAME();
    antlr4::tree::TerminalNode *WS();
    DirectiveArgsContext *directiveArgs();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  DottedDirectiveContext* dottedDirective();

  class  DirectiveArgsContext : public antlr4::ParserRuleContext {
  public:
    DirectiveArgsContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    std::vector<DirectiveArgContext *> directiveArg();
    DirectiveArgContext* directiveArg(size_t i);
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  DirectiveArgsContext* directiveArgs();

  class  DirectiveArgContext : public antlr4::ParserRuleContext {
  public:
    DirectiveArgContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STRING();
    NameContext *name();
    AttRegContext *attReg();
    ExpressionContext *expression();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  DirectiveArgContext* directiveArg();

  class  LabelContext : public antlr4::ParserRuleContext {
  public:
    LabelContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    NameContext *name();
    antlr4::tree::TerminalNode *NUMBER();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  LabelContext* label();

  class  OperandListContext : public antlr4::ParserRuleContext {
  public:
    OperandListContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    std::vector<OperandContext *> operand();
    OperandContext* operand(size_t i);
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  OperandListContext* operandList();

  class  OperandContext : public antlr4::ParserRuleContext {
  public:
    OperandContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    BaseMemoryContext *baseMemory();
    ValueContext *value();
    MemoryContext *memory();
    MemoryIndirectContext *memoryIndirect();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  OperandContext* operand();

  class  BaseMemoryContext : public antlr4::ParserRuleContext {
  public:
    BaseMemoryContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    RegisterTermContext *registerTerm();
    NameContext *name();
    ValueContext *value();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  BaseMemoryContext* baseMemory();

  class  MemoryContext : public antlr4::ParserRuleContext {
  public:
    MemoryContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    AddressContext *address();
    NameContext *name();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);
    antlr4::tree::TerminalNode *PTR();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  MemoryContext* memory();

  class  MemoryIndirectContext : public antlr4::ParserRuleContext {
  public:
    MemoryIndirectContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    AddressContext *address();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  MemoryIndirectContext* memoryIndirect();

  class  AddressContext : public antlr4::ParserRuleContext {
  public:
    AddressContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    std::vector<AddressTermContext *> addressTerm();
    AddressTermContext* addressTerm(size_t i);
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AddressContext* address();

  class  AddressTermContext : public antlr4::ParserRuleContext {
  public:
    AddressTermContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    AddressPartContext *addressPart();
    NameSuffixContext *nameSuffix();
    ScaledTermContext *scaledTerm();
    RegisterTermContext *registerTerm();
    AddressFormulaContext *addressFormula();
    antlr4::tree::TerminalNode *WS();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AddressTermContext* addressTerm();

  class  AddressFormulaContext : public antlr4::ParserRuleContext {
  public:
    AddressFormulaContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    ExpressionContext *expression();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);
    std::vector<AddressFormulaContext *> addressFormula();
    AddressFormulaContext* addressFormula(size_t i);
    NameContext *name();
    NumberContext *number();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AddressFormulaContext* addressFormula();
  AddressFormulaContext* addressFormula(int precedence);
  class  NameSuffixContext : public antlr4::ParserRuleContext {
  public:
    NameSuffixContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    std::vector<NameContext *> name();
    NameContext* name(size_t i);
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  NameSuffixContext* nameSuffix();

  class  ScaledTermContext : public antlr4::ParserRuleContext {
  public:
    ScaledTermContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    NumberContext *number();
    RegisterTermContext *registerTerm();
    NameContext *name();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ScaledTermContext* scaledTerm();

  class  ValueContext : public antlr4::ParserRuleContext {
  public:
    ValueContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    AddressPartContext *addressPart();
    SuffixPartContext *suffixPart();
    ExpressionContext *expression();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ValueContext* value();

  class  SuffixPartContext : public antlr4::ParserRuleContext {
  public:
    SuffixPartContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    ExpressionContext *expression();
    NameContext *name();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  SuffixPartContext* suffixPart();

  class  AddressPartContext : public antlr4::ParserRuleContext {
  public:
    AddressPartContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    NameContext *name();
    ExpressionContext *expression();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AddressPartContext* addressPart();

  class  RegisterTermContext : public antlr4::ParserRuleContext {
  public:
    RegisterTermContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *REG();
    antlr4::tree::TerminalNode *PC();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  RegisterTermContext* registerTerm();

  class  ExpressionContext : public antlr4::ParserRuleContext {
  public:
    ExpressionContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    std::vector<ExpressionContext *> expression();
    ExpressionContext* expression(size_t i);
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);
    NameContext *name();
    NumberContext *number();
    RegisterTermContext *registerTerm();
    antlr4::tree::TerminalNode *LABEL_REF();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ExpressionContext* expression();
  ExpressionContext* expression(int precedence);
  class  AttOperandListContext : public antlr4::ParserRuleContext {
  public:
    AttOperandListContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    std::vector<AttOperandContext *> attOperand();
    AttOperandContext* attOperand(size_t i);
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AttOperandListContext* attOperandList();

  class  AttOperandContext : public antlr4::ParserRuleContext {
  public:
    AttOperandContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    AttRegisterContext *attRegister();
    AttImmediateContext *attImmediate();
    AttIndirectTargetContext *attIndirectTarget();
    AttScaledIndexContext *attScaledIndex();
    AttIndexedContext *attIndexed();
    AttRegisterIndirectContext *attRegisterIndirect();
    ValueContext *value();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AttOperandContext* attOperand();

  class  AttDisplacementContext : public antlr4::ParserRuleContext {
  public:
    AttDisplacementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    ValueContext *value();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AttDisplacementContext* attDisplacement();

  class  AttRegContext : public antlr4::ParserRuleContext {
  public:
    AttRegContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *REG();
    antlr4::tree::TerminalNode *PC();
    antlr4::tree::TerminalNode *NAME();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AttRegContext* attReg();

  class  AttRegisterContext : public antlr4::ParserRuleContext {
  public:
    AttRegisterContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    AttRegContext *attReg();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AttRegisterContext* attRegister();

  class  AttRegisterIndirectContext : public antlr4::ParserRuleContext {
  public:
    AttRegisterIndirectContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    AttRegContext *attReg();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AttRegisterIndirectContext* attRegisterIndirect();

  class  AttImmediateContext : public antlr4::ParserRuleContext {
  public:
    AttImmediateContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    ValueContext *value();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AttImmediateContext* attImmediate();

  class  AttIndexedContext : public antlr4::ParserRuleContext {
  public:
    AttIndexedContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    AttDisplacementContext *attDisplacement();
    AttRegContext *attReg();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AttIndexedContext* attIndexed();

  class  AttScaledIndexContext : public antlr4::ParserRuleContext {
  public:
    AttScaledIndexContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    std::vector<AttRegContext *> attReg();
    AttRegContext* attReg(size_t i);
    AttDisplacementContext *attDisplacement();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);
    NumberContext *number();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AttScaledIndexContext* attScaledIndex();

  class  AttIndirectTargetContext : public antlr4::ParserRuleContext {
  public:
    AttIndirectTargetContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    AttScaledIndexContext *attScaledIndex();
    AttIndexedContext *attIndexed();
    AttRegisterIndirectContext *attRegisterIndirect();
    AttRegContext *attReg();
    antlr4::tree::TerminalNode *WS();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AttIndirectTargetContext* attIndirectTarget();

  class  String_Context : public antlr4::ParserRuleContext {
  public:
    String_Context(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STRING();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  String_Context* string_();

  class  NameContext : public antlr4::ParserRuleContext {
  public:
    NameContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *NAME();
    antlr4::tree::TerminalNode *SECTION_NAME();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  NameContext* name();

  class  NumberContext : public antlr4::ParserRuleContext {
  public:
    NumberContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *HEX();
    antlr4::tree::TerminalNode *BYTE();
    antlr4::tree::TerminalNode *NUMBER();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  NumberContext* number();

  class  MnemonicContext : public antlr4::ParserRuleContext {
  public:
    MnemonicContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *NAME();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  MnemonicContext* mnemonic();

  class  DataDirectiveContext : public antlr4::ParserRuleContext {
  public:
    DataDirectiveContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *DATA_BYTE();
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);
    ExpressionListContext *expressionList();
    antlr4::tree::TerminalNode *DATA_STRING();
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *DATA_STRINGZ();
    antlr4::tree::TerminalNode *DATA_WORD();
    antlr4::tree::TerminalNode *DATA_SHORT();
    antlr4::tree::TerminalNode *DATA_LONG();
    antlr4::tree::TerminalNode *DATA_QUAD();
    antlr4::tree::TerminalNode *DATA_ADDR();
    antlr4::tree::TerminalNode *SPACE();
    std::vector<ExpressionContext *> expression();
    ExpressionContext* expression(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  DataDirectiveContext* dataDirective();

  class  ExpressionListContext : public antlr4::ParserRuleContext {
  public:
    ExpressionListContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    std::vector<ExpressionContext *> expression();
    ExpressionContext* expression(size_t i);
    std::vector<antlr4::tree::TerminalNode *> WS();
    antlr4::tree::TerminalNode* WS(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ExpressionListContext* expressionList();


  bool sempred(antlr4::RuleContext *_localctx, size_t ruleIndex, size_t predicateIndex) override;

  bool addressFormulaSempred(AddressFormulaContext *_localctx, size_t predicateIndex);
  bool expressionSempred(ExpressionContext *_localctx, size_t predicateIndex);

  // By default the static state used to implement the parser is lazily initialized during the first
  // call to the constructor. You can call this function if you wish to initialize the static state
  // ahead of time.
  static void initialize();

private:
};


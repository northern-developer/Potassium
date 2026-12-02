
// Generated from src/grammar/ptasmMachine.g4 by ANTLR 4.13.2


#include "ptasmMachineVisitor.h"

#include "ptasmMachineParser.h"


using namespace antlrcpp;

using namespace antlr4;

namespace {

struct PtasmMachineParserStaticData final {
  PtasmMachineParserStaticData(std::vector<std::string> ruleNames,
                        std::vector<std::string> literalNames,
                        std::vector<std::string> symbolicNames)
      : ruleNames(std::move(ruleNames)), literalNames(std::move(literalNames)),
        symbolicNames(std::move(symbolicNames)),
        vocabulary(this->literalNames, this->symbolicNames) {}

  PtasmMachineParserStaticData(const PtasmMachineParserStaticData&) = delete;
  PtasmMachineParserStaticData(PtasmMachineParserStaticData&&) = delete;
  PtasmMachineParserStaticData& operator=(const PtasmMachineParserStaticData&) = delete;
  PtasmMachineParserStaticData& operator=(PtasmMachineParserStaticData&&) = delete;

  std::vector<antlr4::dfa::DFA> decisionToDFA;
  antlr4::atn::PredictionContextCache sharedContextCache;
  const std::vector<std::string> ruleNames;
  const std::vector<std::string> literalNames;
  const std::vector<std::string> symbolicNames;
  const antlr4::dfa::Vocabulary vocabulary;
  antlr4::atn::SerializedATNView serializedATN;
  std::unique_ptr<antlr4::atn::ATN> atn;
};

::antlr4::internal::OnceFlag ptasmmachineParserOnceFlag;
#if ANTLR4_USE_THREAD_LOCAL_CACHE
static thread_local
#endif
std::unique_ptr<PtasmMachineParserStaticData> ptasmmachineParserStaticData = nullptr;

void ptasmmachineParserInitialize() {
#if ANTLR4_USE_THREAD_LOCAL_CACHE
  if (ptasmmachineParserStaticData != nullptr) {
    return;
  }
#else
  assert(ptasmmachineParserStaticData == nullptr);
#endif
  auto staticData = std::make_unique<PtasmMachineParserStaticData>(
    std::vector<std::string>{
      "operandPattern", "semantics", "condition", "expansion", "patternOperand", 
      "patternMode", "patternAddress", "patternWord", "wordChoice", "alternatives", 
      "valueName", "addressPart", "statement", "call", "callee", "value", 
      "placeholder", "dottedName", "asmInstruction", "mnemonic", "asmOperand", 
      "asmAddress", "asmValue"
    },
    std::vector<std::string>{
      "", "','", "';'", "':'", "'['", "']'", "'+'", "'*'", "'|'", "'='", 
      "'-'", "'%'", "'@'", "'('", "')'", "'{'", "'}'", "'.'"
    },
    std::vector<std::string>{
      "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", 
      "", "NAME", "LABEL_REF", "NUMBER", "OPERAND", "WS"
    }
  );
  static const int32_t serializedATNSegment[] = {
  	4,1,22,269,2,0,7,0,2,1,7,1,2,2,7,2,2,3,7,3,2,4,7,4,2,5,7,5,2,6,7,6,2,
  	7,7,7,2,8,7,8,2,9,7,9,2,10,7,10,2,11,7,11,2,12,7,12,2,13,7,13,2,14,7,
  	14,2,15,7,15,2,16,7,16,2,17,7,17,2,18,7,18,2,19,7,19,2,20,7,20,2,21,7,
  	21,2,22,7,22,1,0,1,0,1,0,5,0,50,8,0,10,0,12,0,53,9,0,3,0,55,8,0,1,0,1,
  	0,1,1,1,1,1,1,5,1,62,8,1,10,1,12,1,65,9,1,1,1,3,1,68,8,1,3,1,70,8,1,1,
  	1,1,1,1,2,1,2,1,2,1,3,1,3,1,3,5,3,80,8,3,10,3,12,3,83,9,3,1,3,3,3,86,
  	8,3,1,3,1,3,1,4,1,4,3,4,92,8,4,1,4,1,4,1,5,1,5,1,5,1,5,1,5,1,5,3,5,102,
  	8,5,1,5,1,5,1,5,1,5,1,5,1,5,1,5,3,5,111,8,5,3,5,113,8,5,1,6,1,6,1,6,1,
  	6,1,6,3,6,120,8,6,5,6,122,8,6,10,6,12,6,125,9,6,1,7,1,7,1,7,5,7,130,8,
  	7,10,7,12,7,133,9,7,1,8,1,8,3,8,137,8,8,1,9,1,9,1,9,5,9,142,8,9,10,9,
  	12,9,145,9,9,1,10,1,10,1,10,3,10,150,8,10,1,10,3,10,153,8,10,1,11,3,11,
  	156,8,11,1,11,1,11,1,11,1,11,1,11,1,12,1,12,1,13,1,13,1,13,1,13,1,13,
  	5,13,170,8,13,10,13,12,13,173,9,13,3,13,175,8,13,1,13,1,13,1,14,1,14,
  	3,14,181,8,14,1,15,1,15,3,15,185,8,15,1,15,1,15,1,15,1,15,3,15,191,8,
  	15,1,16,1,16,1,16,1,16,1,17,1,17,1,17,5,17,200,8,17,10,17,12,17,203,9,
  	17,1,18,1,18,3,18,207,8,18,1,18,1,18,1,18,1,18,5,18,213,8,18,10,18,12,
  	18,216,9,18,3,18,218,8,18,1,19,1,19,1,19,5,19,223,8,19,10,19,12,19,226,
  	9,19,1,20,1,20,1,20,1,20,1,20,1,20,1,20,1,20,1,20,1,20,1,20,3,20,239,
  	8,20,1,21,1,21,1,21,1,21,1,21,3,21,246,8,21,5,21,248,8,21,10,21,12,21,
  	251,9,21,1,22,3,22,254,8,22,1,22,1,22,1,22,1,22,1,22,1,22,3,22,262,8,
  	22,1,22,1,22,1,22,3,22,267,8,22,1,22,0,0,23,0,2,4,6,8,10,12,14,16,18,
  	20,22,24,26,28,30,32,34,36,38,40,42,44,0,3,1,0,11,12,2,0,18,18,20,20,
  	2,0,6,6,10,10,287,0,54,1,0,0,0,2,69,1,0,0,0,4,73,1,0,0,0,6,76,1,0,0,0,
  	8,91,1,0,0,0,10,112,1,0,0,0,12,114,1,0,0,0,14,126,1,0,0,0,16,136,1,0,
  	0,0,18,138,1,0,0,0,20,146,1,0,0,0,22,155,1,0,0,0,24,162,1,0,0,0,26,164,
  	1,0,0,0,28,180,1,0,0,0,30,190,1,0,0,0,32,192,1,0,0,0,34,196,1,0,0,0,36,
  	206,1,0,0,0,38,219,1,0,0,0,40,238,1,0,0,0,42,240,1,0,0,0,44,266,1,0,0,
  	0,46,51,3,8,4,0,47,48,5,1,0,0,48,50,3,8,4,0,49,47,1,0,0,0,50,53,1,0,0,
  	0,51,49,1,0,0,0,51,52,1,0,0,0,52,55,1,0,0,0,53,51,1,0,0,0,54,46,1,0,0,
  	0,54,55,1,0,0,0,55,56,1,0,0,0,56,57,5,0,0,1,57,1,1,0,0,0,58,63,3,24,12,
  	0,59,60,5,2,0,0,60,62,3,24,12,0,61,59,1,0,0,0,62,65,1,0,0,0,63,61,1,0,
  	0,0,63,64,1,0,0,0,64,67,1,0,0,0,65,63,1,0,0,0,66,68,5,2,0,0,67,66,1,0,
  	0,0,67,68,1,0,0,0,68,70,1,0,0,0,69,58,1,0,0,0,69,70,1,0,0,0,70,71,1,0,
  	0,0,71,72,5,0,0,1,72,3,1,0,0,0,73,74,3,26,13,0,74,75,5,0,0,1,75,5,1,0,
  	0,0,76,81,3,36,18,0,77,78,5,2,0,0,78,80,3,36,18,0,79,77,1,0,0,0,80,83,
  	1,0,0,0,81,79,1,0,0,0,81,82,1,0,0,0,82,85,1,0,0,0,83,81,1,0,0,0,84,86,
  	5,2,0,0,85,84,1,0,0,0,85,86,1,0,0,0,86,87,1,0,0,0,87,88,5,0,0,1,88,7,
  	1,0,0,0,89,90,5,18,0,0,90,92,5,3,0,0,91,89,1,0,0,0,91,92,1,0,0,0,92,93,
  	1,0,0,0,93,94,3,10,5,0,94,9,1,0,0,0,95,113,3,14,7,0,96,97,5,4,0,0,97,
  	98,3,12,6,0,98,101,5,5,0,0,99,100,5,3,0,0,100,102,5,20,0,0,101,99,1,0,
  	0,0,101,102,1,0,0,0,102,113,1,0,0,0,103,104,5,4,0,0,104,105,5,4,0,0,105,
  	106,3,12,6,0,106,107,5,5,0,0,107,110,5,5,0,0,108,109,5,3,0,0,109,111,
  	5,20,0,0,110,108,1,0,0,0,110,111,1,0,0,0,111,113,1,0,0,0,112,95,1,0,0,
  	0,112,96,1,0,0,0,112,103,1,0,0,0,113,11,1,0,0,0,114,123,3,14,7,0,115,
  	116,5,6,0,0,116,119,3,14,7,0,117,118,5,7,0,0,118,120,3,14,7,0,119,117,
  	1,0,0,0,119,120,1,0,0,0,120,122,1,0,0,0,121,115,1,0,0,0,122,125,1,0,0,
  	0,123,121,1,0,0,0,123,124,1,0,0,0,124,13,1,0,0,0,125,123,1,0,0,0,126,
  	131,3,16,8,0,127,128,5,8,0,0,128,130,3,16,8,0,129,127,1,0,0,0,130,133,
  	1,0,0,0,131,129,1,0,0,0,131,132,1,0,0,0,132,15,1,0,0,0,133,131,1,0,0,
  	0,134,137,3,22,11,0,135,137,3,20,10,0,136,134,1,0,0,0,136,135,1,0,0,0,
  	137,17,1,0,0,0,138,143,3,20,10,0,139,140,5,8,0,0,140,142,3,20,10,0,141,
  	139,1,0,0,0,142,145,1,0,0,0,143,141,1,0,0,0,143,144,1,0,0,0,144,19,1,
  	0,0,0,145,143,1,0,0,0,146,152,5,18,0,0,147,149,5,9,0,0,148,150,5,10,0,
  	0,149,148,1,0,0,0,149,150,1,0,0,0,150,151,1,0,0,0,151,153,5,20,0,0,152,
  	147,1,0,0,0,152,153,1,0,0,0,153,21,1,0,0,0,154,156,7,0,0,0,155,154,1,
  	0,0,0,155,156,1,0,0,0,156,157,1,0,0,0,157,158,5,18,0,0,158,159,5,13,0,
  	0,159,160,3,18,9,0,160,161,5,14,0,0,161,23,1,0,0,0,162,163,3,26,13,0,
  	163,25,1,0,0,0,164,165,3,28,14,0,165,174,5,13,0,0,166,171,3,30,15,0,167,
  	168,5,1,0,0,168,170,3,30,15,0,169,167,1,0,0,0,170,173,1,0,0,0,171,169,
  	1,0,0,0,171,172,1,0,0,0,172,175,1,0,0,0,173,171,1,0,0,0,174,166,1,0,0,
  	0,174,175,1,0,0,0,175,176,1,0,0,0,176,177,5,14,0,0,177,27,1,0,0,0,178,
  	181,3,34,17,0,179,181,3,32,16,0,180,178,1,0,0,0,180,179,1,0,0,0,181,29,
  	1,0,0,0,182,191,3,26,13,0,183,185,5,10,0,0,184,183,1,0,0,0,184,185,1,
  	0,0,0,185,186,1,0,0,0,186,191,5,20,0,0,187,191,3,34,17,0,188,191,5,21,
  	0,0,189,191,3,32,16,0,190,182,1,0,0,0,190,184,1,0,0,0,190,187,1,0,0,0,
  	190,188,1,0,0,0,190,189,1,0,0,0,191,31,1,0,0,0,192,193,5,15,0,0,193,194,
  	5,18,0,0,194,195,5,16,0,0,195,33,1,0,0,0,196,201,5,18,0,0,197,198,5,17,
  	0,0,198,200,7,1,0,0,199,197,1,0,0,0,200,203,1,0,0,0,201,199,1,0,0,0,201,
  	202,1,0,0,0,202,35,1,0,0,0,203,201,1,0,0,0,204,205,5,20,0,0,205,207,5,
  	3,0,0,206,204,1,0,0,0,206,207,1,0,0,0,207,208,1,0,0,0,208,217,3,38,19,
  	0,209,214,3,40,20,0,210,211,5,1,0,0,211,213,3,40,20,0,212,210,1,0,0,0,
  	213,216,1,0,0,0,214,212,1,0,0,0,214,215,1,0,0,0,215,218,1,0,0,0,216,214,
  	1,0,0,0,217,209,1,0,0,0,217,218,1,0,0,0,218,37,1,0,0,0,219,224,5,18,0,
  	0,220,221,5,17,0,0,221,223,5,18,0,0,222,220,1,0,0,0,223,226,1,0,0,0,224,
  	222,1,0,0,0,224,225,1,0,0,0,225,39,1,0,0,0,226,224,1,0,0,0,227,239,3,
  	44,22,0,228,229,5,4,0,0,229,230,3,42,21,0,230,231,5,5,0,0,231,239,1,0,
  	0,0,232,233,5,4,0,0,233,234,5,4,0,0,234,235,3,42,21,0,235,236,5,5,0,0,
  	236,237,5,5,0,0,237,239,1,0,0,0,238,227,1,0,0,0,238,228,1,0,0,0,238,232,
  	1,0,0,0,239,41,1,0,0,0,240,249,3,44,22,0,241,242,7,2,0,0,242,245,3,44,
  	22,0,243,244,5,7,0,0,244,246,3,44,22,0,245,243,1,0,0,0,245,246,1,0,0,
  	0,246,248,1,0,0,0,247,241,1,0,0,0,248,251,1,0,0,0,249,247,1,0,0,0,249,
  	250,1,0,0,0,250,43,1,0,0,0,251,249,1,0,0,0,252,254,5,11,0,0,253,252,1,
  	0,0,0,253,254,1,0,0,0,254,255,1,0,0,0,255,256,5,18,0,0,256,257,5,13,0,
  	0,257,258,3,44,22,0,258,259,5,14,0,0,259,267,1,0,0,0,260,262,5,10,0,0,
  	261,260,1,0,0,0,261,262,1,0,0,0,262,263,1,0,0,0,263,267,5,20,0,0,264,
  	267,5,18,0,0,265,267,5,19,0,0,266,253,1,0,0,0,266,261,1,0,0,0,266,264,
  	1,0,0,0,266,265,1,0,0,0,267,45,1,0,0,0,35,51,54,63,67,69,81,85,91,101,
  	110,112,119,123,131,136,143,149,152,155,171,174,180,184,190,201,206,214,
  	217,224,238,245,249,253,261,266
  };
  staticData->serializedATN = antlr4::atn::SerializedATNView(serializedATNSegment, sizeof(serializedATNSegment) / sizeof(serializedATNSegment[0]));

  antlr4::atn::ATNDeserializer deserializer;
  staticData->atn = deserializer.deserialize(staticData->serializedATN);

  const size_t count = staticData->atn->getNumberOfDecisions();
  staticData->decisionToDFA.reserve(count);
  for (size_t i = 0; i < count; i++) { 
    staticData->decisionToDFA.emplace_back(staticData->atn->getDecisionState(i), i);
  }
  ptasmmachineParserStaticData = std::move(staticData);
}

}

ptasmMachineParser::ptasmMachineParser(TokenStream *input) : ptasmMachineParser(input, antlr4::atn::ParserATNSimulatorOptions()) {}

ptasmMachineParser::ptasmMachineParser(TokenStream *input, const antlr4::atn::ParserATNSimulatorOptions &options) : Parser(input) {
  ptasmMachineParser::initialize();
  _interpreter = new atn::ParserATNSimulator(this, *ptasmmachineParserStaticData->atn, ptasmmachineParserStaticData->decisionToDFA, ptasmmachineParserStaticData->sharedContextCache, options);
}

ptasmMachineParser::~ptasmMachineParser() {
  delete _interpreter;
}

const atn::ATN& ptasmMachineParser::getATN() const {
  return *ptasmmachineParserStaticData->atn;
}

std::string ptasmMachineParser::getGrammarFileName() const {
  return "ptasmMachine.g4";
}

const std::vector<std::string>& ptasmMachineParser::getRuleNames() const {
  return ptasmmachineParserStaticData->ruleNames;
}

const dfa::Vocabulary& ptasmMachineParser::getVocabulary() const {
  return ptasmmachineParserStaticData->vocabulary;
}

antlr4::atn::SerializedATNView ptasmMachineParser::getSerializedATN() const {
  return ptasmmachineParserStaticData->serializedATN;
}


//----------------- OperandPatternContext ------------------------------------------------------------------

ptasmMachineParser::OperandPatternContext::OperandPatternContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* ptasmMachineParser::OperandPatternContext::EOF() {
  return getToken(ptasmMachineParser::EOF, 0);
}

std::vector<ptasmMachineParser::PatternOperandContext *> ptasmMachineParser::OperandPatternContext::patternOperand() {
  return getRuleContexts<ptasmMachineParser::PatternOperandContext>();
}

ptasmMachineParser::PatternOperandContext* ptasmMachineParser::OperandPatternContext::patternOperand(size_t i) {
  return getRuleContext<ptasmMachineParser::PatternOperandContext>(i);
}


size_t ptasmMachineParser::OperandPatternContext::getRuleIndex() const {
  return ptasmMachineParser::RuleOperandPattern;
}


std::any ptasmMachineParser::OperandPatternContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitOperandPattern(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::OperandPatternContext* ptasmMachineParser::operandPattern() {
  OperandPatternContext *_localctx = _tracker.createInstance<OperandPatternContext>(_ctx, getState());
  enterRule(_localctx, 0, ptasmMachineParser::RuleOperandPattern);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(54);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & 268304) != 0)) {
      setState(46);
      patternOperand();
      setState(51);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while (_la == ptasmMachineParser::T__0) {
        setState(47);
        match(ptasmMachineParser::T__0);
        setState(48);
        patternOperand();
        setState(53);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
    }
    setState(56);
    match(ptasmMachineParser::EOF);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- SemanticsContext ------------------------------------------------------------------

ptasmMachineParser::SemanticsContext::SemanticsContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* ptasmMachineParser::SemanticsContext::EOF() {
  return getToken(ptasmMachineParser::EOF, 0);
}

std::vector<ptasmMachineParser::StatementContext *> ptasmMachineParser::SemanticsContext::statement() {
  return getRuleContexts<ptasmMachineParser::StatementContext>();
}

ptasmMachineParser::StatementContext* ptasmMachineParser::SemanticsContext::statement(size_t i) {
  return getRuleContext<ptasmMachineParser::StatementContext>(i);
}


size_t ptasmMachineParser::SemanticsContext::getRuleIndex() const {
  return ptasmMachineParser::RuleSemantics;
}


std::any ptasmMachineParser::SemanticsContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitSemantics(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::SemanticsContext* ptasmMachineParser::semantics() {
  SemanticsContext *_localctx = _tracker.createInstance<SemanticsContext>(_ctx, getState());
  enterRule(_localctx, 2, ptasmMachineParser::RuleSemantics);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    size_t alt;
    enterOuterAlt(_localctx, 1);
    setState(69);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == ptasmMachineParser::T__14

    || _la == ptasmMachineParser::NAME) {
      setState(58);
      statement();
      setState(63);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 2, _ctx);
      while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
        if (alt == 1) {
          setState(59);
          match(ptasmMachineParser::T__1);
          setState(60);
          statement(); 
        }
        setState(65);
        _errHandler->sync(this);
        alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 2, _ctx);
      }
      setState(67);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__1) {
        setState(66);
        match(ptasmMachineParser::T__1);
      }
    }
    setState(71);
    match(ptasmMachineParser::EOF);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ConditionContext ------------------------------------------------------------------

ptasmMachineParser::ConditionContext::ConditionContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

ptasmMachineParser::CallContext* ptasmMachineParser::ConditionContext::call() {
  return getRuleContext<ptasmMachineParser::CallContext>(0);
}

tree::TerminalNode* ptasmMachineParser::ConditionContext::EOF() {
  return getToken(ptasmMachineParser::EOF, 0);
}


size_t ptasmMachineParser::ConditionContext::getRuleIndex() const {
  return ptasmMachineParser::RuleCondition;
}


std::any ptasmMachineParser::ConditionContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitCondition(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::ConditionContext* ptasmMachineParser::condition() {
  ConditionContext *_localctx = _tracker.createInstance<ConditionContext>(_ctx, getState());
  enterRule(_localctx, 4, ptasmMachineParser::RuleCondition);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(73);
    call();
    setState(74);
    match(ptasmMachineParser::EOF);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ExpansionContext ------------------------------------------------------------------

ptasmMachineParser::ExpansionContext::ExpansionContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

std::vector<ptasmMachineParser::AsmInstructionContext *> ptasmMachineParser::ExpansionContext::asmInstruction() {
  return getRuleContexts<ptasmMachineParser::AsmInstructionContext>();
}

ptasmMachineParser::AsmInstructionContext* ptasmMachineParser::ExpansionContext::asmInstruction(size_t i) {
  return getRuleContext<ptasmMachineParser::AsmInstructionContext>(i);
}

tree::TerminalNode* ptasmMachineParser::ExpansionContext::EOF() {
  return getToken(ptasmMachineParser::EOF, 0);
}


size_t ptasmMachineParser::ExpansionContext::getRuleIndex() const {
  return ptasmMachineParser::RuleExpansion;
}


std::any ptasmMachineParser::ExpansionContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitExpansion(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::ExpansionContext* ptasmMachineParser::expansion() {
  ExpansionContext *_localctx = _tracker.createInstance<ExpansionContext>(_ctx, getState());
  enterRule(_localctx, 6, ptasmMachineParser::RuleExpansion);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    size_t alt;
    enterOuterAlt(_localctx, 1);
    setState(76);
    asmInstruction();
    setState(81);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 5, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        setState(77);
        match(ptasmMachineParser::T__1);
        setState(78);
        asmInstruction(); 
      }
      setState(83);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 5, _ctx);
    }
    setState(85);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == ptasmMachineParser::T__1) {
      setState(84);
      match(ptasmMachineParser::T__1);
    }
    setState(87);
    match(ptasmMachineParser::EOF);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- PatternOperandContext ------------------------------------------------------------------

ptasmMachineParser::PatternOperandContext::PatternOperandContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

ptasmMachineParser::PatternModeContext* ptasmMachineParser::PatternOperandContext::patternMode() {
  return getRuleContext<ptasmMachineParser::PatternModeContext>(0);
}

tree::TerminalNode* ptasmMachineParser::PatternOperandContext::NAME() {
  return getToken(ptasmMachineParser::NAME, 0);
}


size_t ptasmMachineParser::PatternOperandContext::getRuleIndex() const {
  return ptasmMachineParser::RulePatternOperand;
}


std::any ptasmMachineParser::PatternOperandContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitPatternOperand(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::PatternOperandContext* ptasmMachineParser::patternOperand() {
  PatternOperandContext *_localctx = _tracker.createInstance<PatternOperandContext>(_ctx, getState());
  enterRule(_localctx, 8, ptasmMachineParser::RulePatternOperand);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(91);
    _errHandler->sync(this);

    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 7, _ctx)) {
    case 1: {
      setState(89);
      match(ptasmMachineParser::NAME);
      setState(90);
      match(ptasmMachineParser::T__2);
      break;
    }

    default:
      break;
    }
    setState(93);
    patternMode();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- PatternModeContext ------------------------------------------------------------------

ptasmMachineParser::PatternModeContext::PatternModeContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

ptasmMachineParser::PatternWordContext* ptasmMachineParser::PatternModeContext::patternWord() {
  return getRuleContext<ptasmMachineParser::PatternWordContext>(0);
}

ptasmMachineParser::PatternAddressContext* ptasmMachineParser::PatternModeContext::patternAddress() {
  return getRuleContext<ptasmMachineParser::PatternAddressContext>(0);
}

tree::TerminalNode* ptasmMachineParser::PatternModeContext::NUMBER() {
  return getToken(ptasmMachineParser::NUMBER, 0);
}


size_t ptasmMachineParser::PatternModeContext::getRuleIndex() const {
  return ptasmMachineParser::RulePatternMode;
}


std::any ptasmMachineParser::PatternModeContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitPatternMode(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::PatternModeContext* ptasmMachineParser::patternMode() {
  PatternModeContext *_localctx = _tracker.createInstance<PatternModeContext>(_ctx, getState());
  enterRule(_localctx, 10, ptasmMachineParser::RulePatternMode);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(112);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 10, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(95);
      patternWord();
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(96);
      match(ptasmMachineParser::T__3);
      setState(97);
      patternAddress();
      setState(98);
      match(ptasmMachineParser::T__4);
      setState(101);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__2) {
        setState(99);
        match(ptasmMachineParser::T__2);
        setState(100);
        match(ptasmMachineParser::NUMBER);
      }
      break;
    }

    case 3: {
      enterOuterAlt(_localctx, 3);
      setState(103);
      match(ptasmMachineParser::T__3);
      setState(104);
      match(ptasmMachineParser::T__3);
      setState(105);
      patternAddress();
      setState(106);
      match(ptasmMachineParser::T__4);
      setState(107);
      match(ptasmMachineParser::T__4);
      setState(110);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__2) {
        setState(108);
        match(ptasmMachineParser::T__2);
        setState(109);
        match(ptasmMachineParser::NUMBER);
      }
      break;
    }

    default:
      break;
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- PatternAddressContext ------------------------------------------------------------------

ptasmMachineParser::PatternAddressContext::PatternAddressContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

std::vector<ptasmMachineParser::PatternWordContext *> ptasmMachineParser::PatternAddressContext::patternWord() {
  return getRuleContexts<ptasmMachineParser::PatternWordContext>();
}

ptasmMachineParser::PatternWordContext* ptasmMachineParser::PatternAddressContext::patternWord(size_t i) {
  return getRuleContext<ptasmMachineParser::PatternWordContext>(i);
}


size_t ptasmMachineParser::PatternAddressContext::getRuleIndex() const {
  return ptasmMachineParser::RulePatternAddress;
}


std::any ptasmMachineParser::PatternAddressContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitPatternAddress(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::PatternAddressContext* ptasmMachineParser::patternAddress() {
  PatternAddressContext *_localctx = _tracker.createInstance<PatternAddressContext>(_ctx, getState());
  enterRule(_localctx, 12, ptasmMachineParser::RulePatternAddress);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(114);
    patternWord();
    setState(123);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == ptasmMachineParser::T__5) {
      setState(115);
      match(ptasmMachineParser::T__5);
      setState(116);
      patternWord();
      setState(119);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__6) {
        setState(117);
        match(ptasmMachineParser::T__6);
        setState(118);
        patternWord();
      }
      setState(125);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- PatternWordContext ------------------------------------------------------------------

ptasmMachineParser::PatternWordContext::PatternWordContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

std::vector<ptasmMachineParser::WordChoiceContext *> ptasmMachineParser::PatternWordContext::wordChoice() {
  return getRuleContexts<ptasmMachineParser::WordChoiceContext>();
}

ptasmMachineParser::WordChoiceContext* ptasmMachineParser::PatternWordContext::wordChoice(size_t i) {
  return getRuleContext<ptasmMachineParser::WordChoiceContext>(i);
}


size_t ptasmMachineParser::PatternWordContext::getRuleIndex() const {
  return ptasmMachineParser::RulePatternWord;
}


std::any ptasmMachineParser::PatternWordContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitPatternWord(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::PatternWordContext* ptasmMachineParser::patternWord() {
  PatternWordContext *_localctx = _tracker.createInstance<PatternWordContext>(_ctx, getState());
  enterRule(_localctx, 14, ptasmMachineParser::RulePatternWord);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(126);
    wordChoice();
    setState(131);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == ptasmMachineParser::T__7) {
      setState(127);
      match(ptasmMachineParser::T__7);
      setState(128);
      wordChoice();
      setState(133);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- WordChoiceContext ------------------------------------------------------------------

ptasmMachineParser::WordChoiceContext::WordChoiceContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

ptasmMachineParser::AddressPartContext* ptasmMachineParser::WordChoiceContext::addressPart() {
  return getRuleContext<ptasmMachineParser::AddressPartContext>(0);
}

ptasmMachineParser::ValueNameContext* ptasmMachineParser::WordChoiceContext::valueName() {
  return getRuleContext<ptasmMachineParser::ValueNameContext>(0);
}


size_t ptasmMachineParser::WordChoiceContext::getRuleIndex() const {
  return ptasmMachineParser::RuleWordChoice;
}


std::any ptasmMachineParser::WordChoiceContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitWordChoice(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::WordChoiceContext* ptasmMachineParser::wordChoice() {
  WordChoiceContext *_localctx = _tracker.createInstance<WordChoiceContext>(_ctx, getState());
  enterRule(_localctx, 16, ptasmMachineParser::RuleWordChoice);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(136);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 14, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(134);
      addressPart();
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(135);
      valueName();
      break;
    }

    default:
      break;
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- AlternativesContext ------------------------------------------------------------------

ptasmMachineParser::AlternativesContext::AlternativesContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

std::vector<ptasmMachineParser::ValueNameContext *> ptasmMachineParser::AlternativesContext::valueName() {
  return getRuleContexts<ptasmMachineParser::ValueNameContext>();
}

ptasmMachineParser::ValueNameContext* ptasmMachineParser::AlternativesContext::valueName(size_t i) {
  return getRuleContext<ptasmMachineParser::ValueNameContext>(i);
}


size_t ptasmMachineParser::AlternativesContext::getRuleIndex() const {
  return ptasmMachineParser::RuleAlternatives;
}


std::any ptasmMachineParser::AlternativesContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitAlternatives(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::AlternativesContext* ptasmMachineParser::alternatives() {
  AlternativesContext *_localctx = _tracker.createInstance<AlternativesContext>(_ctx, getState());
  enterRule(_localctx, 18, ptasmMachineParser::RuleAlternatives);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(138);
    valueName();
    setState(143);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == ptasmMachineParser::T__7) {
      setState(139);
      match(ptasmMachineParser::T__7);
      setState(140);
      valueName();
      setState(145);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ValueNameContext ------------------------------------------------------------------

ptasmMachineParser::ValueNameContext::ValueNameContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* ptasmMachineParser::ValueNameContext::NAME() {
  return getToken(ptasmMachineParser::NAME, 0);
}

tree::TerminalNode* ptasmMachineParser::ValueNameContext::NUMBER() {
  return getToken(ptasmMachineParser::NUMBER, 0);
}


size_t ptasmMachineParser::ValueNameContext::getRuleIndex() const {
  return ptasmMachineParser::RuleValueName;
}


std::any ptasmMachineParser::ValueNameContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitValueName(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::ValueNameContext* ptasmMachineParser::valueName() {
  ValueNameContext *_localctx = _tracker.createInstance<ValueNameContext>(_ctx, getState());
  enterRule(_localctx, 20, ptasmMachineParser::RuleValueName);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(146);
    match(ptasmMachineParser::NAME);
    setState(152);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == ptasmMachineParser::T__8) {
      setState(147);
      match(ptasmMachineParser::T__8);
      setState(149);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__9) {
        setState(148);
        match(ptasmMachineParser::T__9);
      }
      setState(151);
      match(ptasmMachineParser::NUMBER);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- AddressPartContext ------------------------------------------------------------------

ptasmMachineParser::AddressPartContext::AddressPartContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* ptasmMachineParser::AddressPartContext::NAME() {
  return getToken(ptasmMachineParser::NAME, 0);
}

ptasmMachineParser::AlternativesContext* ptasmMachineParser::AddressPartContext::alternatives() {
  return getRuleContext<ptasmMachineParser::AlternativesContext>(0);
}


size_t ptasmMachineParser::AddressPartContext::getRuleIndex() const {
  return ptasmMachineParser::RuleAddressPart;
}


std::any ptasmMachineParser::AddressPartContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitAddressPart(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::AddressPartContext* ptasmMachineParser::addressPart() {
  AddressPartContext *_localctx = _tracker.createInstance<AddressPartContext>(_ctx, getState());
  enterRule(_localctx, 22, ptasmMachineParser::RuleAddressPart);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(155);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == ptasmMachineParser::T__10

    || _la == ptasmMachineParser::T__11) {
      setState(154);
      _la = _input->LA(1);
      if (!(_la == ptasmMachineParser::T__10

      || _la == ptasmMachineParser::T__11)) {
      _errHandler->recoverInline(this);
      }
      else {
        _errHandler->reportMatch(this);
        consume();
      }
    }
    setState(157);
    match(ptasmMachineParser::NAME);
    setState(158);
    match(ptasmMachineParser::T__12);
    setState(159);
    alternatives();
    setState(160);
    match(ptasmMachineParser::T__13);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- StatementContext ------------------------------------------------------------------

ptasmMachineParser::StatementContext::StatementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

ptasmMachineParser::CallContext* ptasmMachineParser::StatementContext::call() {
  return getRuleContext<ptasmMachineParser::CallContext>(0);
}


size_t ptasmMachineParser::StatementContext::getRuleIndex() const {
  return ptasmMachineParser::RuleStatement;
}


std::any ptasmMachineParser::StatementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitStatement(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::StatementContext* ptasmMachineParser::statement() {
  StatementContext *_localctx = _tracker.createInstance<StatementContext>(_ctx, getState());
  enterRule(_localctx, 24, ptasmMachineParser::RuleStatement);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(162);
    call();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- CallContext ------------------------------------------------------------------

ptasmMachineParser::CallContext::CallContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

ptasmMachineParser::CalleeContext* ptasmMachineParser::CallContext::callee() {
  return getRuleContext<ptasmMachineParser::CalleeContext>(0);
}

std::vector<ptasmMachineParser::ValueContext *> ptasmMachineParser::CallContext::value() {
  return getRuleContexts<ptasmMachineParser::ValueContext>();
}

ptasmMachineParser::ValueContext* ptasmMachineParser::CallContext::value(size_t i) {
  return getRuleContext<ptasmMachineParser::ValueContext>(i);
}


size_t ptasmMachineParser::CallContext::getRuleIndex() const {
  return ptasmMachineParser::RuleCall;
}


std::any ptasmMachineParser::CallContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitCall(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::CallContext* ptasmMachineParser::call() {
  CallContext *_localctx = _tracker.createInstance<CallContext>(_ctx, getState());
  enterRule(_localctx, 26, ptasmMachineParser::RuleCall);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(164);
    callee();
    setState(165);
    match(ptasmMachineParser::T__12);
    setState(174);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & 3441664) != 0)) {
      setState(166);
      value();
      setState(171);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while (_la == ptasmMachineParser::T__0) {
        setState(167);
        match(ptasmMachineParser::T__0);
        setState(168);
        value();
        setState(173);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
    }
    setState(176);
    match(ptasmMachineParser::T__13);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- CalleeContext ------------------------------------------------------------------

ptasmMachineParser::CalleeContext::CalleeContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

ptasmMachineParser::DottedNameContext* ptasmMachineParser::CalleeContext::dottedName() {
  return getRuleContext<ptasmMachineParser::DottedNameContext>(0);
}

ptasmMachineParser::PlaceholderContext* ptasmMachineParser::CalleeContext::placeholder() {
  return getRuleContext<ptasmMachineParser::PlaceholderContext>(0);
}


size_t ptasmMachineParser::CalleeContext::getRuleIndex() const {
  return ptasmMachineParser::RuleCallee;
}


std::any ptasmMachineParser::CalleeContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitCallee(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::CalleeContext* ptasmMachineParser::callee() {
  CalleeContext *_localctx = _tracker.createInstance<CalleeContext>(_ctx, getState());
  enterRule(_localctx, 28, ptasmMachineParser::RuleCallee);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(180);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case ptasmMachineParser::NAME: {
        enterOuterAlt(_localctx, 1);
        setState(178);
        dottedName();
        break;
      }

      case ptasmMachineParser::T__14: {
        enterOuterAlt(_localctx, 2);
        setState(179);
        placeholder();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ValueContext ------------------------------------------------------------------

ptasmMachineParser::ValueContext::ValueContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

ptasmMachineParser::CallContext* ptasmMachineParser::ValueContext::call() {
  return getRuleContext<ptasmMachineParser::CallContext>(0);
}

tree::TerminalNode* ptasmMachineParser::ValueContext::NUMBER() {
  return getToken(ptasmMachineParser::NUMBER, 0);
}

ptasmMachineParser::DottedNameContext* ptasmMachineParser::ValueContext::dottedName() {
  return getRuleContext<ptasmMachineParser::DottedNameContext>(0);
}

tree::TerminalNode* ptasmMachineParser::ValueContext::OPERAND() {
  return getToken(ptasmMachineParser::OPERAND, 0);
}

ptasmMachineParser::PlaceholderContext* ptasmMachineParser::ValueContext::placeholder() {
  return getRuleContext<ptasmMachineParser::PlaceholderContext>(0);
}


size_t ptasmMachineParser::ValueContext::getRuleIndex() const {
  return ptasmMachineParser::RuleValue;
}


std::any ptasmMachineParser::ValueContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitValue(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::ValueContext* ptasmMachineParser::value() {
  ValueContext *_localctx = _tracker.createInstance<ValueContext>(_ctx, getState());
  enterRule(_localctx, 30, ptasmMachineParser::RuleValue);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(190);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 23, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(182);
      call();
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(184);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__9) {
        setState(183);
        match(ptasmMachineParser::T__9);
      }
      setState(186);
      match(ptasmMachineParser::NUMBER);
      break;
    }

    case 3: {
      enterOuterAlt(_localctx, 3);
      setState(187);
      dottedName();
      break;
    }

    case 4: {
      enterOuterAlt(_localctx, 4);
      setState(188);
      match(ptasmMachineParser::OPERAND);
      break;
    }

    case 5: {
      enterOuterAlt(_localctx, 5);
      setState(189);
      placeholder();
      break;
    }

    default:
      break;
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- PlaceholderContext ------------------------------------------------------------------

ptasmMachineParser::PlaceholderContext::PlaceholderContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* ptasmMachineParser::PlaceholderContext::NAME() {
  return getToken(ptasmMachineParser::NAME, 0);
}


size_t ptasmMachineParser::PlaceholderContext::getRuleIndex() const {
  return ptasmMachineParser::RulePlaceholder;
}


std::any ptasmMachineParser::PlaceholderContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitPlaceholder(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::PlaceholderContext* ptasmMachineParser::placeholder() {
  PlaceholderContext *_localctx = _tracker.createInstance<PlaceholderContext>(_ctx, getState());
  enterRule(_localctx, 32, ptasmMachineParser::RulePlaceholder);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(192);
    match(ptasmMachineParser::T__14);
    setState(193);
    match(ptasmMachineParser::NAME);
    setState(194);
    match(ptasmMachineParser::T__15);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- DottedNameContext ------------------------------------------------------------------

ptasmMachineParser::DottedNameContext::DottedNameContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

std::vector<tree::TerminalNode *> ptasmMachineParser::DottedNameContext::NAME() {
  return getTokens(ptasmMachineParser::NAME);
}

tree::TerminalNode* ptasmMachineParser::DottedNameContext::NAME(size_t i) {
  return getToken(ptasmMachineParser::NAME, i);
}

std::vector<tree::TerminalNode *> ptasmMachineParser::DottedNameContext::NUMBER() {
  return getTokens(ptasmMachineParser::NUMBER);
}

tree::TerminalNode* ptasmMachineParser::DottedNameContext::NUMBER(size_t i) {
  return getToken(ptasmMachineParser::NUMBER, i);
}


size_t ptasmMachineParser::DottedNameContext::getRuleIndex() const {
  return ptasmMachineParser::RuleDottedName;
}


std::any ptasmMachineParser::DottedNameContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitDottedName(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::DottedNameContext* ptasmMachineParser::dottedName() {
  DottedNameContext *_localctx = _tracker.createInstance<DottedNameContext>(_ctx, getState());
  enterRule(_localctx, 34, ptasmMachineParser::RuleDottedName);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(196);
    match(ptasmMachineParser::NAME);
    setState(201);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == ptasmMachineParser::T__16) {
      setState(197);
      match(ptasmMachineParser::T__16);
      setState(198);
      _la = _input->LA(1);
      if (!(_la == ptasmMachineParser::NAME

      || _la == ptasmMachineParser::NUMBER)) {
      _errHandler->recoverInline(this);
      }
      else {
        _errHandler->reportMatch(this);
        consume();
      }
      setState(203);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- AsmInstructionContext ------------------------------------------------------------------

ptasmMachineParser::AsmInstructionContext::AsmInstructionContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

ptasmMachineParser::MnemonicContext* ptasmMachineParser::AsmInstructionContext::mnemonic() {
  return getRuleContext<ptasmMachineParser::MnemonicContext>(0);
}

tree::TerminalNode* ptasmMachineParser::AsmInstructionContext::NUMBER() {
  return getToken(ptasmMachineParser::NUMBER, 0);
}

std::vector<ptasmMachineParser::AsmOperandContext *> ptasmMachineParser::AsmInstructionContext::asmOperand() {
  return getRuleContexts<ptasmMachineParser::AsmOperandContext>();
}

ptasmMachineParser::AsmOperandContext* ptasmMachineParser::AsmInstructionContext::asmOperand(size_t i) {
  return getRuleContext<ptasmMachineParser::AsmOperandContext>(i);
}


size_t ptasmMachineParser::AsmInstructionContext::getRuleIndex() const {
  return ptasmMachineParser::RuleAsmInstruction;
}


std::any ptasmMachineParser::AsmInstructionContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitAsmInstruction(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::AsmInstructionContext* ptasmMachineParser::asmInstruction() {
  AsmInstructionContext *_localctx = _tracker.createInstance<AsmInstructionContext>(_ctx, getState());
  enterRule(_localctx, 36, ptasmMachineParser::RuleAsmInstruction);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(206);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == ptasmMachineParser::NUMBER) {
      setState(204);
      match(ptasmMachineParser::NUMBER);
      setState(205);
      match(ptasmMachineParser::T__2);
    }
    setState(208);
    mnemonic();
    setState(217);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & 1838096) != 0)) {
      setState(209);
      asmOperand();
      setState(214);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while (_la == ptasmMachineParser::T__0) {
        setState(210);
        match(ptasmMachineParser::T__0);
        setState(211);
        asmOperand();
        setState(216);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- MnemonicContext ------------------------------------------------------------------

ptasmMachineParser::MnemonicContext::MnemonicContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

std::vector<tree::TerminalNode *> ptasmMachineParser::MnemonicContext::NAME() {
  return getTokens(ptasmMachineParser::NAME);
}

tree::TerminalNode* ptasmMachineParser::MnemonicContext::NAME(size_t i) {
  return getToken(ptasmMachineParser::NAME, i);
}


size_t ptasmMachineParser::MnemonicContext::getRuleIndex() const {
  return ptasmMachineParser::RuleMnemonic;
}


std::any ptasmMachineParser::MnemonicContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitMnemonic(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::MnemonicContext* ptasmMachineParser::mnemonic() {
  MnemonicContext *_localctx = _tracker.createInstance<MnemonicContext>(_ctx, getState());
  enterRule(_localctx, 38, ptasmMachineParser::RuleMnemonic);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(219);
    match(ptasmMachineParser::NAME);
    setState(224);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == ptasmMachineParser::T__16) {
      setState(220);
      match(ptasmMachineParser::T__16);
      setState(221);
      match(ptasmMachineParser::NAME);
      setState(226);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- AsmOperandContext ------------------------------------------------------------------

ptasmMachineParser::AsmOperandContext::AsmOperandContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

ptasmMachineParser::AsmValueContext* ptasmMachineParser::AsmOperandContext::asmValue() {
  return getRuleContext<ptasmMachineParser::AsmValueContext>(0);
}

ptasmMachineParser::AsmAddressContext* ptasmMachineParser::AsmOperandContext::asmAddress() {
  return getRuleContext<ptasmMachineParser::AsmAddressContext>(0);
}


size_t ptasmMachineParser::AsmOperandContext::getRuleIndex() const {
  return ptasmMachineParser::RuleAsmOperand;
}


std::any ptasmMachineParser::AsmOperandContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitAsmOperand(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::AsmOperandContext* ptasmMachineParser::asmOperand() {
  AsmOperandContext *_localctx = _tracker.createInstance<AsmOperandContext>(_ctx, getState());
  enterRule(_localctx, 40, ptasmMachineParser::RuleAsmOperand);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(238);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 29, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(227);
      asmValue();
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(228);
      match(ptasmMachineParser::T__3);
      setState(229);
      asmAddress();
      setState(230);
      match(ptasmMachineParser::T__4);
      break;
    }

    case 3: {
      enterOuterAlt(_localctx, 3);
      setState(232);
      match(ptasmMachineParser::T__3);
      setState(233);
      match(ptasmMachineParser::T__3);
      setState(234);
      asmAddress();
      setState(235);
      match(ptasmMachineParser::T__4);
      setState(236);
      match(ptasmMachineParser::T__4);
      break;
    }

    default:
      break;
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- AsmAddressContext ------------------------------------------------------------------

ptasmMachineParser::AsmAddressContext::AsmAddressContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

std::vector<ptasmMachineParser::AsmValueContext *> ptasmMachineParser::AsmAddressContext::asmValue() {
  return getRuleContexts<ptasmMachineParser::AsmValueContext>();
}

ptasmMachineParser::AsmValueContext* ptasmMachineParser::AsmAddressContext::asmValue(size_t i) {
  return getRuleContext<ptasmMachineParser::AsmValueContext>(i);
}


size_t ptasmMachineParser::AsmAddressContext::getRuleIndex() const {
  return ptasmMachineParser::RuleAsmAddress;
}


std::any ptasmMachineParser::AsmAddressContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitAsmAddress(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::AsmAddressContext* ptasmMachineParser::asmAddress() {
  AsmAddressContext *_localctx = _tracker.createInstance<AsmAddressContext>(_ctx, getState());
  enterRule(_localctx, 42, ptasmMachineParser::RuleAsmAddress);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(240);
    asmValue();
    setState(249);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == ptasmMachineParser::T__5

    || _la == ptasmMachineParser::T__9) {
      setState(241);
      _la = _input->LA(1);
      if (!(_la == ptasmMachineParser::T__5

      || _la == ptasmMachineParser::T__9)) {
      _errHandler->recoverInline(this);
      }
      else {
        _errHandler->reportMatch(this);
        consume();
      }
      setState(242);
      asmValue();
      setState(245);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__6) {
        setState(243);
        match(ptasmMachineParser::T__6);
        setState(244);
        asmValue();
      }
      setState(251);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- AsmValueContext ------------------------------------------------------------------

ptasmMachineParser::AsmValueContext::AsmValueContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* ptasmMachineParser::AsmValueContext::NAME() {
  return getToken(ptasmMachineParser::NAME, 0);
}

ptasmMachineParser::AsmValueContext* ptasmMachineParser::AsmValueContext::asmValue() {
  return getRuleContext<ptasmMachineParser::AsmValueContext>(0);
}

tree::TerminalNode* ptasmMachineParser::AsmValueContext::NUMBER() {
  return getToken(ptasmMachineParser::NUMBER, 0);
}

tree::TerminalNode* ptasmMachineParser::AsmValueContext::LABEL_REF() {
  return getToken(ptasmMachineParser::LABEL_REF, 0);
}


size_t ptasmMachineParser::AsmValueContext::getRuleIndex() const {
  return ptasmMachineParser::RuleAsmValue;
}


std::any ptasmMachineParser::AsmValueContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<ptasmMachineVisitor*>(visitor))
    return parserVisitor->visitAsmValue(this);
  else
    return visitor->visitChildren(this);
}

ptasmMachineParser::AsmValueContext* ptasmMachineParser::asmValue() {
  AsmValueContext *_localctx = _tracker.createInstance<AsmValueContext>(_ctx, getState());
  enterRule(_localctx, 44, ptasmMachineParser::RuleAsmValue);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(266);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 34, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(253);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__10) {
        setState(252);
        match(ptasmMachineParser::T__10);
      }
      setState(255);
      match(ptasmMachineParser::NAME);
      setState(256);
      match(ptasmMachineParser::T__12);
      setState(257);
      asmValue();
      setState(258);
      match(ptasmMachineParser::T__13);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(261);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__9) {
        setState(260);
        match(ptasmMachineParser::T__9);
      }
      setState(263);
      match(ptasmMachineParser::NUMBER);
      break;
    }

    case 3: {
      enterOuterAlt(_localctx, 3);
      setState(264);
      match(ptasmMachineParser::NAME);
      break;
    }

    case 4: {
      enterOuterAlt(_localctx, 4);
      setState(265);
      match(ptasmMachineParser::LABEL_REF);
      break;
    }

    default:
      break;
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

void ptasmMachineParser::initialize() {
#if ANTLR4_USE_THREAD_LOCAL_CACHE
  ptasmmachineParserInitialize();
#else
  ::antlr4::internal::call_once(ptasmmachineParserOnceFlag, ptasmmachineParserInitialize);
#endif
}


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
      "patternMode", "patternAddress", "patternWord", "alternatives", "valueName", 
      "addressPart", "statement", "call", "callee", "value", "placeholder", 
      "dottedName", "asmInstruction", "mnemonic", "asmOperand", "asmAddress", 
      "asmValue"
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
  	4,1,22,259,2,0,7,0,2,1,7,1,2,2,7,2,2,3,7,3,2,4,7,4,2,5,7,5,2,6,7,6,2,
  	7,7,7,2,8,7,8,2,9,7,9,2,10,7,10,2,11,7,11,2,12,7,12,2,13,7,13,2,14,7,
  	14,2,15,7,15,2,16,7,16,2,17,7,17,2,18,7,18,2,19,7,19,2,20,7,20,2,21,7,
  	21,1,0,1,0,1,0,5,0,48,8,0,10,0,12,0,51,9,0,3,0,53,8,0,1,0,1,0,1,1,1,1,
  	1,1,5,1,60,8,1,10,1,12,1,63,9,1,1,1,3,1,66,8,1,3,1,68,8,1,1,1,1,1,1,2,
  	1,2,1,2,1,3,1,3,1,3,5,3,78,8,3,10,3,12,3,81,9,3,1,3,3,3,84,8,3,1,3,1,
  	3,1,4,1,4,3,4,90,8,4,1,4,1,4,1,5,1,5,1,5,1,5,1,5,1,5,3,5,100,8,5,1,5,
  	1,5,1,5,1,5,1,5,1,5,1,5,3,5,109,8,5,3,5,111,8,5,1,6,1,6,1,6,1,6,1,6,3,
  	6,118,8,6,5,6,120,8,6,10,6,12,6,123,9,6,1,7,1,7,3,7,127,8,7,1,8,1,8,1,
  	8,5,8,132,8,8,10,8,12,8,135,9,8,1,9,1,9,1,9,3,9,140,8,9,1,9,3,9,143,8,
  	9,1,10,3,10,146,8,10,1,10,1,10,1,10,1,10,1,10,1,11,1,11,1,12,1,12,1,12,
  	1,12,1,12,5,12,160,8,12,10,12,12,12,163,9,12,3,12,165,8,12,1,12,1,12,
  	1,13,1,13,3,13,171,8,13,1,14,1,14,3,14,175,8,14,1,14,1,14,1,14,1,14,3,
  	14,181,8,14,1,15,1,15,1,15,1,15,1,16,1,16,1,16,5,16,190,8,16,10,16,12,
  	16,193,9,16,1,17,1,17,3,17,197,8,17,1,17,1,17,1,17,1,17,5,17,203,8,17,
  	10,17,12,17,206,9,17,3,17,208,8,17,1,18,1,18,1,18,5,18,213,8,18,10,18,
  	12,18,216,9,18,1,19,1,19,1,19,1,19,1,19,1,19,1,19,1,19,1,19,1,19,1,19,
  	3,19,229,8,19,1,20,1,20,1,20,1,20,1,20,3,20,236,8,20,5,20,238,8,20,10,
  	20,12,20,241,9,20,1,21,3,21,244,8,21,1,21,1,21,1,21,1,21,1,21,1,21,3,
  	21,252,8,21,1,21,1,21,1,21,3,21,257,8,21,1,21,0,0,22,0,2,4,6,8,10,12,
  	14,16,18,20,22,24,26,28,30,32,34,36,38,40,42,0,3,1,0,11,12,2,0,18,18,
  	20,20,2,0,6,6,10,10,277,0,52,1,0,0,0,2,67,1,0,0,0,4,71,1,0,0,0,6,74,1,
  	0,0,0,8,89,1,0,0,0,10,110,1,0,0,0,12,112,1,0,0,0,14,126,1,0,0,0,16,128,
  	1,0,0,0,18,136,1,0,0,0,20,145,1,0,0,0,22,152,1,0,0,0,24,154,1,0,0,0,26,
  	170,1,0,0,0,28,180,1,0,0,0,30,182,1,0,0,0,32,186,1,0,0,0,34,196,1,0,0,
  	0,36,209,1,0,0,0,38,228,1,0,0,0,40,230,1,0,0,0,42,256,1,0,0,0,44,49,3,
  	8,4,0,45,46,5,1,0,0,46,48,3,8,4,0,47,45,1,0,0,0,48,51,1,0,0,0,49,47,1,
  	0,0,0,49,50,1,0,0,0,50,53,1,0,0,0,51,49,1,0,0,0,52,44,1,0,0,0,52,53,1,
  	0,0,0,53,54,1,0,0,0,54,55,5,0,0,1,55,1,1,0,0,0,56,61,3,22,11,0,57,58,
  	5,2,0,0,58,60,3,22,11,0,59,57,1,0,0,0,60,63,1,0,0,0,61,59,1,0,0,0,61,
  	62,1,0,0,0,62,65,1,0,0,0,63,61,1,0,0,0,64,66,5,2,0,0,65,64,1,0,0,0,65,
  	66,1,0,0,0,66,68,1,0,0,0,67,56,1,0,0,0,67,68,1,0,0,0,68,69,1,0,0,0,69,
  	70,5,0,0,1,70,3,1,0,0,0,71,72,3,24,12,0,72,73,5,0,0,1,73,5,1,0,0,0,74,
  	79,3,34,17,0,75,76,5,2,0,0,76,78,3,34,17,0,77,75,1,0,0,0,78,81,1,0,0,
  	0,79,77,1,0,0,0,79,80,1,0,0,0,80,83,1,0,0,0,81,79,1,0,0,0,82,84,5,2,0,
  	0,83,82,1,0,0,0,83,84,1,0,0,0,84,85,1,0,0,0,85,86,5,0,0,1,86,7,1,0,0,
  	0,87,88,5,18,0,0,88,90,5,3,0,0,89,87,1,0,0,0,89,90,1,0,0,0,90,91,1,0,
  	0,0,91,92,3,10,5,0,92,9,1,0,0,0,93,111,3,14,7,0,94,95,5,4,0,0,95,96,3,
  	12,6,0,96,99,5,5,0,0,97,98,5,3,0,0,98,100,5,20,0,0,99,97,1,0,0,0,99,100,
  	1,0,0,0,100,111,1,0,0,0,101,102,5,4,0,0,102,103,5,4,0,0,103,104,3,12,
  	6,0,104,105,5,5,0,0,105,108,5,5,0,0,106,107,5,3,0,0,107,109,5,20,0,0,
  	108,106,1,0,0,0,108,109,1,0,0,0,109,111,1,0,0,0,110,93,1,0,0,0,110,94,
  	1,0,0,0,110,101,1,0,0,0,111,11,1,0,0,0,112,121,3,14,7,0,113,114,5,6,0,
  	0,114,117,3,14,7,0,115,116,5,7,0,0,116,118,3,14,7,0,117,115,1,0,0,0,117,
  	118,1,0,0,0,118,120,1,0,0,0,119,113,1,0,0,0,120,123,1,0,0,0,121,119,1,
  	0,0,0,121,122,1,0,0,0,122,13,1,0,0,0,123,121,1,0,0,0,124,127,3,20,10,
  	0,125,127,3,16,8,0,126,124,1,0,0,0,126,125,1,0,0,0,127,15,1,0,0,0,128,
  	133,3,18,9,0,129,130,5,8,0,0,130,132,3,18,9,0,131,129,1,0,0,0,132,135,
  	1,0,0,0,133,131,1,0,0,0,133,134,1,0,0,0,134,17,1,0,0,0,135,133,1,0,0,
  	0,136,142,5,18,0,0,137,139,5,9,0,0,138,140,5,10,0,0,139,138,1,0,0,0,139,
  	140,1,0,0,0,140,141,1,0,0,0,141,143,5,20,0,0,142,137,1,0,0,0,142,143,
  	1,0,0,0,143,19,1,0,0,0,144,146,7,0,0,0,145,144,1,0,0,0,145,146,1,0,0,
  	0,146,147,1,0,0,0,147,148,5,18,0,0,148,149,5,13,0,0,149,150,3,16,8,0,
  	150,151,5,14,0,0,151,21,1,0,0,0,152,153,3,24,12,0,153,23,1,0,0,0,154,
  	155,3,26,13,0,155,164,5,13,0,0,156,161,3,28,14,0,157,158,5,1,0,0,158,
  	160,3,28,14,0,159,157,1,0,0,0,160,163,1,0,0,0,161,159,1,0,0,0,161,162,
  	1,0,0,0,162,165,1,0,0,0,163,161,1,0,0,0,164,156,1,0,0,0,164,165,1,0,0,
  	0,165,166,1,0,0,0,166,167,5,14,0,0,167,25,1,0,0,0,168,171,3,32,16,0,169,
  	171,3,30,15,0,170,168,1,0,0,0,170,169,1,0,0,0,171,27,1,0,0,0,172,181,
  	3,24,12,0,173,175,5,10,0,0,174,173,1,0,0,0,174,175,1,0,0,0,175,176,1,
  	0,0,0,176,181,5,20,0,0,177,181,3,32,16,0,178,181,5,21,0,0,179,181,3,30,
  	15,0,180,172,1,0,0,0,180,174,1,0,0,0,180,177,1,0,0,0,180,178,1,0,0,0,
  	180,179,1,0,0,0,181,29,1,0,0,0,182,183,5,15,0,0,183,184,5,18,0,0,184,
  	185,5,16,0,0,185,31,1,0,0,0,186,191,5,18,0,0,187,188,5,17,0,0,188,190,
  	7,1,0,0,189,187,1,0,0,0,190,193,1,0,0,0,191,189,1,0,0,0,191,192,1,0,0,
  	0,192,33,1,0,0,0,193,191,1,0,0,0,194,195,5,20,0,0,195,197,5,3,0,0,196,
  	194,1,0,0,0,196,197,1,0,0,0,197,198,1,0,0,0,198,207,3,36,18,0,199,204,
  	3,38,19,0,200,201,5,1,0,0,201,203,3,38,19,0,202,200,1,0,0,0,203,206,1,
  	0,0,0,204,202,1,0,0,0,204,205,1,0,0,0,205,208,1,0,0,0,206,204,1,0,0,0,
  	207,199,1,0,0,0,207,208,1,0,0,0,208,35,1,0,0,0,209,214,5,18,0,0,210,211,
  	5,17,0,0,211,213,5,18,0,0,212,210,1,0,0,0,213,216,1,0,0,0,214,212,1,0,
  	0,0,214,215,1,0,0,0,215,37,1,0,0,0,216,214,1,0,0,0,217,229,3,42,21,0,
  	218,219,5,4,0,0,219,220,3,40,20,0,220,221,5,5,0,0,221,229,1,0,0,0,222,
  	223,5,4,0,0,223,224,5,4,0,0,224,225,3,40,20,0,225,226,5,5,0,0,226,227,
  	5,5,0,0,227,229,1,0,0,0,228,217,1,0,0,0,228,218,1,0,0,0,228,222,1,0,0,
  	0,229,39,1,0,0,0,230,239,3,42,21,0,231,232,7,2,0,0,232,235,3,42,21,0,
  	233,234,5,7,0,0,234,236,3,42,21,0,235,233,1,0,0,0,235,236,1,0,0,0,236,
  	238,1,0,0,0,237,231,1,0,0,0,238,241,1,0,0,0,239,237,1,0,0,0,239,240,1,
  	0,0,0,240,41,1,0,0,0,241,239,1,0,0,0,242,244,5,11,0,0,243,242,1,0,0,0,
  	243,244,1,0,0,0,244,245,1,0,0,0,245,246,5,18,0,0,246,247,5,13,0,0,247,
  	248,3,42,21,0,248,249,5,14,0,0,249,257,1,0,0,0,250,252,5,10,0,0,251,250,
  	1,0,0,0,251,252,1,0,0,0,252,253,1,0,0,0,253,257,5,20,0,0,254,257,5,18,
  	0,0,255,257,5,19,0,0,256,243,1,0,0,0,256,251,1,0,0,0,256,254,1,0,0,0,
  	256,255,1,0,0,0,257,43,1,0,0,0,34,49,52,61,65,67,79,83,89,99,108,110,
  	117,121,126,133,139,142,145,161,164,170,174,180,191,196,204,207,214,228,
  	235,239,243,251,256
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
    setState(52);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & 268304) != 0)) {
      setState(44);
      patternOperand();
      setState(49);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while (_la == ptasmMachineParser::T__0) {
        setState(45);
        match(ptasmMachineParser::T__0);
        setState(46);
        patternOperand();
        setState(51);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
    }
    setState(54);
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
    setState(67);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == ptasmMachineParser::T__14

    || _la == ptasmMachineParser::NAME) {
      setState(56);
      statement();
      setState(61);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 2, _ctx);
      while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
        if (alt == 1) {
          setState(57);
          match(ptasmMachineParser::T__1);
          setState(58);
          statement(); 
        }
        setState(63);
        _errHandler->sync(this);
        alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 2, _ctx);
      }
      setState(65);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__1) {
        setState(64);
        match(ptasmMachineParser::T__1);
      }
    }
    setState(69);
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
    setState(71);
    call();
    setState(72);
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
    setState(74);
    asmInstruction();
    setState(79);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 5, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        setState(75);
        match(ptasmMachineParser::T__1);
        setState(76);
        asmInstruction(); 
      }
      setState(81);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 5, _ctx);
    }
    setState(83);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == ptasmMachineParser::T__1) {
      setState(82);
      match(ptasmMachineParser::T__1);
    }
    setState(85);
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
    setState(89);
    _errHandler->sync(this);

    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 7, _ctx)) {
    case 1: {
      setState(87);
      match(ptasmMachineParser::NAME);
      setState(88);
      match(ptasmMachineParser::T__2);
      break;
    }

    default:
      break;
    }
    setState(91);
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
    setState(110);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 10, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(93);
      patternWord();
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(94);
      match(ptasmMachineParser::T__3);
      setState(95);
      patternAddress();
      setState(96);
      match(ptasmMachineParser::T__4);
      setState(99);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__2) {
        setState(97);
        match(ptasmMachineParser::T__2);
        setState(98);
        match(ptasmMachineParser::NUMBER);
      }
      break;
    }

    case 3: {
      enterOuterAlt(_localctx, 3);
      setState(101);
      match(ptasmMachineParser::T__3);
      setState(102);
      match(ptasmMachineParser::T__3);
      setState(103);
      patternAddress();
      setState(104);
      match(ptasmMachineParser::T__4);
      setState(105);
      match(ptasmMachineParser::T__4);
      setState(108);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__2) {
        setState(106);
        match(ptasmMachineParser::T__2);
        setState(107);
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
    setState(112);
    patternWord();
    setState(121);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == ptasmMachineParser::T__5) {
      setState(113);
      match(ptasmMachineParser::T__5);
      setState(114);
      patternWord();
      setState(117);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__6) {
        setState(115);
        match(ptasmMachineParser::T__6);
        setState(116);
        patternWord();
      }
      setState(123);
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

ptasmMachineParser::AddressPartContext* ptasmMachineParser::PatternWordContext::addressPart() {
  return getRuleContext<ptasmMachineParser::AddressPartContext>(0);
}

ptasmMachineParser::AlternativesContext* ptasmMachineParser::PatternWordContext::alternatives() {
  return getRuleContext<ptasmMachineParser::AlternativesContext>(0);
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

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(126);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 13, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(124);
      addressPart();
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(125);
      alternatives();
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
  enterRule(_localctx, 16, ptasmMachineParser::RuleAlternatives);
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
    setState(128);
    valueName();
    setState(133);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == ptasmMachineParser::T__7) {
      setState(129);
      match(ptasmMachineParser::T__7);
      setState(130);
      valueName();
      setState(135);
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
  enterRule(_localctx, 18, ptasmMachineParser::RuleValueName);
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
    setState(136);
    match(ptasmMachineParser::NAME);
    setState(142);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == ptasmMachineParser::T__8) {
      setState(137);
      match(ptasmMachineParser::T__8);
      setState(139);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__9) {
        setState(138);
        match(ptasmMachineParser::T__9);
      }
      setState(141);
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
  enterRule(_localctx, 20, ptasmMachineParser::RuleAddressPart);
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
    setState(145);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == ptasmMachineParser::T__10

    || _la == ptasmMachineParser::T__11) {
      setState(144);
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
    setState(147);
    match(ptasmMachineParser::NAME);
    setState(148);
    match(ptasmMachineParser::T__12);
    setState(149);
    alternatives();
    setState(150);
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
  enterRule(_localctx, 22, ptasmMachineParser::RuleStatement);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(152);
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
  enterRule(_localctx, 24, ptasmMachineParser::RuleCall);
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
    setState(154);
    callee();
    setState(155);
    match(ptasmMachineParser::T__12);
    setState(164);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & 3441664) != 0)) {
      setState(156);
      value();
      setState(161);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while (_la == ptasmMachineParser::T__0) {
        setState(157);
        match(ptasmMachineParser::T__0);
        setState(158);
        value();
        setState(163);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
    }
    setState(166);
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
  enterRule(_localctx, 26, ptasmMachineParser::RuleCallee);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(170);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case ptasmMachineParser::NAME: {
        enterOuterAlt(_localctx, 1);
        setState(168);
        dottedName();
        break;
      }

      case ptasmMachineParser::T__14: {
        enterOuterAlt(_localctx, 2);
        setState(169);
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
  enterRule(_localctx, 28, ptasmMachineParser::RuleValue);
  size_t _la = 0;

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
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 22, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(172);
      call();
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(174);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__9) {
        setState(173);
        match(ptasmMachineParser::T__9);
      }
      setState(176);
      match(ptasmMachineParser::NUMBER);
      break;
    }

    case 3: {
      enterOuterAlt(_localctx, 3);
      setState(177);
      dottedName();
      break;
    }

    case 4: {
      enterOuterAlt(_localctx, 4);
      setState(178);
      match(ptasmMachineParser::OPERAND);
      break;
    }

    case 5: {
      enterOuterAlt(_localctx, 5);
      setState(179);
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
  enterRule(_localctx, 30, ptasmMachineParser::RulePlaceholder);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(182);
    match(ptasmMachineParser::T__14);
    setState(183);
    match(ptasmMachineParser::NAME);
    setState(184);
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
  enterRule(_localctx, 32, ptasmMachineParser::RuleDottedName);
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
    setState(186);
    match(ptasmMachineParser::NAME);
    setState(191);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == ptasmMachineParser::T__16) {
      setState(187);
      match(ptasmMachineParser::T__16);
      setState(188);
      _la = _input->LA(1);
      if (!(_la == ptasmMachineParser::NAME

      || _la == ptasmMachineParser::NUMBER)) {
      _errHandler->recoverInline(this);
      }
      else {
        _errHandler->reportMatch(this);
        consume();
      }
      setState(193);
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
  enterRule(_localctx, 34, ptasmMachineParser::RuleAsmInstruction);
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
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == ptasmMachineParser::NUMBER) {
      setState(194);
      match(ptasmMachineParser::NUMBER);
      setState(195);
      match(ptasmMachineParser::T__2);
    }
    setState(198);
    mnemonic();
    setState(207);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & 1838096) != 0)) {
      setState(199);
      asmOperand();
      setState(204);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while (_la == ptasmMachineParser::T__0) {
        setState(200);
        match(ptasmMachineParser::T__0);
        setState(201);
        asmOperand();
        setState(206);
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
  enterRule(_localctx, 36, ptasmMachineParser::RuleMnemonic);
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
    setState(209);
    match(ptasmMachineParser::NAME);
    setState(214);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == ptasmMachineParser::T__16) {
      setState(210);
      match(ptasmMachineParser::T__16);
      setState(211);
      match(ptasmMachineParser::NAME);
      setState(216);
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
  enterRule(_localctx, 38, ptasmMachineParser::RuleAsmOperand);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(228);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 28, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(217);
      asmValue();
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(218);
      match(ptasmMachineParser::T__3);
      setState(219);
      asmAddress();
      setState(220);
      match(ptasmMachineParser::T__4);
      break;
    }

    case 3: {
      enterOuterAlt(_localctx, 3);
      setState(222);
      match(ptasmMachineParser::T__3);
      setState(223);
      match(ptasmMachineParser::T__3);
      setState(224);
      asmAddress();
      setState(225);
      match(ptasmMachineParser::T__4);
      setState(226);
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
  enterRule(_localctx, 40, ptasmMachineParser::RuleAsmAddress);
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
    setState(230);
    asmValue();
    setState(239);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == ptasmMachineParser::T__5

    || _la == ptasmMachineParser::T__9) {
      setState(231);
      _la = _input->LA(1);
      if (!(_la == ptasmMachineParser::T__5

      || _la == ptasmMachineParser::T__9)) {
      _errHandler->recoverInline(this);
      }
      else {
        _errHandler->reportMatch(this);
        consume();
      }
      setState(232);
      asmValue();
      setState(235);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__6) {
        setState(233);
        match(ptasmMachineParser::T__6);
        setState(234);
        asmValue();
      }
      setState(241);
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
  enterRule(_localctx, 42, ptasmMachineParser::RuleAsmValue);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(256);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 33, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(243);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__10) {
        setState(242);
        match(ptasmMachineParser::T__10);
      }
      setState(245);
      match(ptasmMachineParser::NAME);
      setState(246);
      match(ptasmMachineParser::T__12);
      setState(247);
      asmValue();
      setState(248);
      match(ptasmMachineParser::T__13);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(251);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == ptasmMachineParser::T__9) {
        setState(250);
        match(ptasmMachineParser::T__9);
      }
      setState(253);
      match(ptasmMachineParser::NUMBER);
      break;
    }

    case 3: {
      enterOuterAlt(_localctx, 3);
      setState(254);
      match(ptasmMachineParser::NAME);
      break;
    }

    case 4: {
      enterOuterAlt(_localctx, 4);
      setState(255);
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

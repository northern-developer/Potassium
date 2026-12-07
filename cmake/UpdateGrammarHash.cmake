# Invoked via `cmake -P` from the regen-parser custom target, after
# regeneration succeeds. Expects ANTLR_GRAMMAR, ANTLR_GRAMMAR_HASH_FILE
# on the command line (-D).
cmake_minimum_required(VERSION 3.24)  # a -P script sets its own policies

file(SHA256 "${ANTLR_GRAMMAR}" GRAMMAR_HASH)
file(WRITE "${ANTLR_GRAMMAR_HASH_FILE}" "${GRAMMAR_HASH}\n")

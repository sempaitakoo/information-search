CXX      = g++
CXXFLAGS = -Wall -Wextra -O2 -std=c++11

HEADERS  = str_util.h dynarray.h hashtable.h porter.h idx_format.h

all: tokenizer indexer search_cli

tokenizer: tokenizer.cpp
	$(CXX) $(CXXFLAGS) -o $@ $<

indexer: indexer.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ indexer.cpp

search_cli: search_cli.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ search_cli.cpp

clean:
	rm -f tokenizer indexer search_cli

.PHONY: all clean

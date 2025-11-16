// Copyright (c) 2017, Nicola Prezza.  All rights reserved.
// Use of this source code is governed
// by a MIT license that can be found in the LICENSE file.

#include <iostream>
#include <fstream>
#include <sstream>
#include <cstdint>
#include <vector>

#include "internal/r_index.hpp"

#include "internal/utils.hpp"

using namespace ri;
using namespace std;

string check = string();//check occurrences on this text

bool hyb=false;

void help(){
	cout << "ri-count: number of occurrences of the input patterns." << endl << endl;

	cout << "Usage: ri-count <index> <patterns>" << endl;
	//cout << "   -h           use hybrid bitvectors instead of elias-fano in both RLBWT and predecessor structures. -h is required "<<endl;
	//cout << "                if the index was built with -h options enabled."<<endl;
	cout << "   <index>      index file (with extension .ri)" << endl;
	cout << "   <patterns>   file with space-separated integers representing the pattern sequence." << endl;
	exit(0);
}

void parse_args(char** argv, int argc, int &ptr){

	assert(ptr<argc);

	string s(argv[ptr]);
	ptr++;

	/*if(s.compare("-h")==0){

		hyb=true;

	}else*/{

		cout << "Error: unknown option " << s << endl;
		help();

	}

}


template<class idx_t>
void count(std::ifstream& in, string patterns){

    using std::chrono::high_resolution_clock;
    using std::chrono::duration_cast;
    using std::chrono::duration;

    string text;
    bool c = false;

    if(check.compare(string()) != 0){

    	c = true;

		ifstream ifs1(check);
		stringstream ss;
		ss << ifs1.rdbuf();//read the file
		text = ss.str();

    }

    auto t1 = high_resolution_clock::now();

    idx_t idx;

	idx.load(in);

	auto t2 = high_resolution_clock::now();

	cout << "searching patterns ... " << endl;
	
	// Helper function to encode bytes the same way as ri-build.cpp
	auto encode_byte = [](unsigned char b, std::string& out) -> void {
		if (b <= 0xFB) {
			// Shift by 2 to avoid 0x0 and 0x1
			out += static_cast<char>(b + 2);
		} else {
			// Use 0xFE as escape byte, encode high bytes as escape sequences
			out += static_cast<char>(0xFE);  // Escape marker
			out += static_cast<char>(b - 0xFC + 2);  // Encode 0xFC->0x02, 0xFD->0x03, 0xFE->0x04, 0xFF->0x05
		}
	};
	
	// Delimiter: same as in ri-build.cpp
	const char delimiter[4] = {static_cast<char>(0xFA), static_cast<char>(0xFA), 
	                          static_cast<char>(0xFA), static_cast<char>(0xFA)};
	
	ifstream ifs(patterns);
	
	// Read entire file and parse space-separated integers
	std::stringstream buffer;
	buffer << ifs.rdbuf();
	std::string file_content = buffer.str();
	ifs.close();
	
	std::stringstream ss(file_content);
	std::string token;
	vector<uint32_t> pattern_integers;
	
	while (ss >> token) {
		uint32_t value = static_cast<uint32_t>(std::stoul(token));
		pattern_integers.push_back(value);
	}
	
	if (pattern_integers.empty()) {
		cout << "Error: no integers found in pattern file" << endl;
		return;
	}
	
	// Build the encoded pattern string
	// Format: Encoded(int1) + Delimiter + Encoded(int2) + Delimiter + ... + Encoded(intN)
	string p = string();
	for (size_t i = 0; i < pattern_integers.size(); i++) {
		if (i > 0) {
			// Add delimiter between integers (same as in indexed string)
			p.append(delimiter, 4);
		}
		
		// Encode the integer
		uint32_t value = pattern_integers[i];
		encode_byte((value & 0xFF), p);
		encode_byte(((value >> 8) & 0xFF), p);
		encode_byte(((value >> 16) & 0xFF), p);
		encode_byte(((value >> 24) & 0xFF), p);
	}
	
	cout << "Pattern: ";
	for (size_t i = 0; i < pattern_integers.size(); i++) {
		if (i > 0) cout << " ";
		cout << pattern_integers[i];
	}
	cout << endl;
	cout << "Pattern length: " << pattern_integers.size() << " integers (" << p.size() << " bytes)" << endl;
	
	auto t3 = high_resolution_clock::now();
	
	ulint occ_tot = idx.occ(p);
	
	cout << "Number of occurrences: " << occ_tot << endl;

	auto t4 = high_resolution_clock::now();

	uint64_t load = std::chrono::duration_cast<std::chrono::milliseconds>(t2 - t1).count();
	cout << "Load time : " << load << " milliseconds" << endl;

	uint64_t search = std::chrono::duration_cast<std::chrono::milliseconds>(t4 - t3).count();
	cout << "Search time : " << search << " milliseconds" << endl;

}

int main(int argc, char** argv){

	if(argc < 3)
		help();

	int ptr = 1;

	while(ptr<argc-2)
		parse_args(argv, argc, ptr);

	string idx_file(argv[ptr]);
	string patt_file(argv[ptr+1]);

	std::ifstream in(idx_file);

	bool fast;

	//fast or small index?
	in.read((char*)&fast,sizeof(fast));

	cout << "Loading r-index" << endl;

	if(hyb){

		count<r_index<sparse_hyb_vector,rle_string_hyb> >(in, patt_file);

	}else{

		count<r_index<> >(in, patt_file);

	}

	in.close();

}

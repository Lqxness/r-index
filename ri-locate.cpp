// Copyright (c) 2017, Nicola Prezza.  All rights reserved.
// Use of this source code is governed
// by a MIT license that can be found in the LICENSE file.

#include <iostream>
#include <fstream>
#include <sstream>
#include <cstdint>
#include <vector>
#include <algorithm>

#include "internal/r_index.hpp"

#include "internal/utils.hpp"

using namespace ri;
using namespace std;

string check = string();//check occurrences on this text
bool hyb=false;
string ofile;

void help(){
	cout << "ri-locate: locate all occurrences of the input patterns." << endl << endl;

	cout << "Usage: ri-locate [options] <index> <patterns> [original_integer_file]" << endl;
	//cout << "   -c <text>    check correctness of each pattern occurrence on this text file (not supported for integer patterns)" << endl;
	//cout << "   -h           use hybrid bitvectors instead of elias-fano in both RLBWT and predecessor structures. -h is required "<<endl;
	//cout << "                if the index was built with -h options enabled."<<endl;
	cout << "   -o <ofile>   write pattern occurrences to this file (ASCII)" << endl;
	cout << "   <index>      index file (with extension .ri)" << endl;
	cout << "   <patterns>   file with space-separated integers representing the pattern sequence." << endl;
	cout << "   [original_integer_file]  optional: original integer file (space-separated) used to build index (needed for integer position conversion)" << endl;
	exit(0);
}

void parse_args(char** argv, int argc, int &ptr){

	assert(ptr<argc);

	string s(argv[ptr]);
	
	// Only process options (arguments starting with '-')
	// If we encounter a non-option argument, stop processing options
	if(s.length() == 0 || s[0] != '-'){
		return; // Not an option, stop processing
	}
	
	ptr++;

	if(s.compare("-c")==0){

		cout << "Warning: -c option (correctness checking) is not supported for integer patterns." << endl;
		cout << "The option will be ignored." << endl;
		if(ptr>=argc){
			cout << "Error: missing parameter after -c option." << endl;
			help();
		}
		ptr++; // Skip the parameter but don't use it

	}else if(s.compare("-o")==0){

		if(ptr>=argc){
			cout << "Error: missing parameter after -o option." << endl;
			help();
		}

		ofile = string(argv[ptr]);
		ptr++;

	}/*else if(s.compare("-h")==0){

		hyb=true;

	}*/else{

		cout << "Error: unknown option " << s << endl;
		help();

	}

}


// Function to convert byte positions to integer positions
// Returns a mapping: byte_position -> integer_position
// The mapping tells us which integer (0-indexed) each byte position belongs to
vector<ulint> build_byte_to_integer_mapping(const string& original_file) {
	vector<ulint> byte_to_int;
	
	// Helper function to encode bytes and return the number of bytes used
	auto encode_byte_count = [](unsigned char b) -> ulint {
		if (b <= 0xFB) {
			return 1;  // Single byte
		} else {
			return 2;  // Escape sequence: 2 bytes
		}
	};
	
	const char delimiter[4] = {static_cast<char>(0xFA), static_cast<char>(0xFA), 
	                          static_cast<char>(0xFA), static_cast<char>(0xFA)};
	
	ifstream fs(original_file);
	
	// Read entire file and parse space-separated integers
	std::stringstream buffer;
	buffer << fs.rdbuf();
	std::string file_content = buffer.str();
	fs.close();
	
	std::stringstream ss(file_content);
	std::string token;
	ulint current_byte_pos = 0;
	ulint integer_index = 0;
	bool first = true;
	
	while (ss >> token) {
		// Add delimiter before each integer (except the first)
		if (!first) {
			// Map delimiter bytes: if a pattern starts at a delimiter position,
			// it means the pattern starts at the integer that follows the delimiter
			// So delimiter bytes map to the integer_index (the integer after the delimiter)
			for (int i = 0; i < 4; i++) {
				byte_to_int.push_back(integer_index);
				current_byte_pos++;
			}
		}
		first = false;
		
		// Encode the integer and map each byte to this integer index
		uint32_t value = static_cast<uint32_t>(std::stoul(token));
		
		// Count bytes for each part of the integer
		ulint byte_count = encode_byte_count((value & 0xFF)) +
		                   encode_byte_count(((value >> 8) & 0xFF)) +
		                   encode_byte_count(((value >> 16) & 0xFF)) +
		                   encode_byte_count(((value >> 24) & 0xFF));
		
		// Map all bytes of this integer to this integer index
		for (ulint i = 0; i < byte_count; i++) {
			byte_to_int.push_back(integer_index);
			current_byte_pos++;
		}
		
		integer_index++;
	}
	
	return byte_to_int;
}

template<class idx_t>
void locate(std::ifstream& in, string patterns, const string& original_file = string()){

    using std::chrono::high_resolution_clock;
    using std::chrono::duration_cast;
    using std::chrono::duration;

    ofstream out;

    if(ofile.compare(string())!=0){

    	out = ofstream(ofile);

    }

    // Note: -c (correctness checking) is disabled for integer patterns
    // The check variable and text loading are kept for compatibility but not used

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
	
	ulint occ_tot = 0;
	
	// Locate all occurrences of the pattern
	auto OCC_byte = idx.locate_all(p);	//occurrences (byte positions)
	occ_tot = OCC_byte.size();
	
	cout << "Number of occurrences: " << occ_tot << endl;
	
	// Convert byte positions to integer positions if original file is provided
	vector<ulint> OCC;
	if (!original_file.empty()) {
		vector<ulint> byte_to_int = build_byte_to_integer_mapping(original_file);
		for (auto byte_pos : OCC_byte) {
			if (byte_pos < byte_to_int.size()) {
				OCC.push_back(byte_to_int[byte_pos]);
			} else {
				// Fallback: if mapping is incomplete, use byte position
				OCC.push_back(byte_pos);
			}
		}
		cout << "Converted positions to integer indices (0-indexed)" << endl;
	} else {
		// No original file provided, use byte positions
		OCC = OCC_byte;
		cout << "Warning: No original integer file provided. Positions are byte offsets." << endl;
		cout << "To get integer positions, provide the original integer file as third argument." << endl;
	}
	
	// Note: Correctness checking (-c flag) is disabled for integer patterns
	// Positions are converted to integer indices if original file is provided

	auto t3 = high_resolution_clock::now();

	//printRSSstat();

	uint64_t load = std::chrono::duration_cast<std::chrono::milliseconds>(t2 - t1).count();
	cout << "Load time : " << load << " milliseconds" << endl;

	uint64_t search = std::chrono::duration_cast<std::chrono::milliseconds>(t3 - t2).count();
	cout << "Total number of occurrences: " << occ_tot << endl;

	cout << "Total time : " << search << " milliseconds" << endl;
	if (occ_tot > 0) {
		cout << "Search time : " << (double)search/occ_tot << " milliseconds/occurrence (total: " << occ_tot << " occurrences)" << endl;
	}
	
	// Sort positions for consistent output
	sort(OCC.begin(),OCC.end());
	
	// Print positions at the end, below all other outputs
	if(ofile.compare(string())!=0){
		// Write to output file
		out << "Found at indices:" << endl;
		for(auto x:OCC) out << (int)x << endl;
	} else {
		// Print to stdout
		cout << "Found at indices:" << endl;
		for(auto x:OCC) cout << (int)x << endl;
	}

}

int main(int argc, char** argv){

	if(argc < 3)
		help();

	int ptr = 1;

	// Process options until we encounter a non-option argument
	while(ptr < argc){
		int old_ptr = ptr;
		parse_args(argv, argc, ptr);
		// If parse_args didn't advance ptr (returned early), we've hit a positional argument
		if(ptr == old_ptr){
			break; // Stop processing options
		}
		// If we've processed enough arguments, stop
		if(ptr >= argc - 2){
			break;
		}
	}

	// Now ptr points to the first positional argument (index file)
	if(ptr >= argc){
		cout << "Error: missing required arguments (index file and patterns file)" << endl;
		help();
	}

	string idx_file(argv[ptr]);
	string patt_file = (ptr+1 < argc) ? string(argv[ptr+1]) : string();
	string original_file = (ptr+2 < argc) ? string(argv[ptr+2]) : string();
	
	if(patt_file.empty()){
		cout << "Error: missing patterns file" << endl;
		help();
	}

	std::ifstream in(idx_file);

	bool fast;

	//fast or small index?
	in.read((char*)&fast,sizeof(fast));

	cout << "Loading r-index" << endl;

	if(hyb){

		//locate<r_index<sparse_hyb_vector,rle_string_hyb> >(in, patt_file, original_file);

	}else{

		locate<r_index<> >(in, patt_file, original_file);

	}

	in.close();

}

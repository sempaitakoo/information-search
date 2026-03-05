#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <chrono>
#include <dirent.h>
#include <cstring>
#include <algorithm>

static bool is_alnum(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

static bool is_digit(char c) { return c >= '0' && c <= '9'; }

static bool is_inner_punct(char c) {
    return c == '-' || c == '\'';
}

static std::string to_lower(const std::string &s) {
    std::string out = s;
    for (size_t i = 0; i < out.size(); i++) {
        if (out[i] >= 'A' && out[i] <= 'Z') out[i] += 32;
    }
    return out;
}

static void tokenize(const std::string &text, std::ostream &out, long long &count, long long &total_len) {
    int n = (int)text.size();
    int i = 0;

    while (i < n) {
        while (i < n && !is_alnum(text[i])) i++;
        if (i >= n) break;

        int start = i;
        while (i < n && (is_alnum(text[i]) || is_inner_punct(text[i]))) i++;

        int end = i;
        while (end > start && is_inner_punct(text[end - 1])) end--;
        while (start < end && is_inner_punct(text[start])) start++;

        if (end - start < 2) continue;

        std::string token = to_lower(text.substr(start, end - start));

        bool all_digits = true;
        for (size_t k = 0; k < token.size(); k++) {
            if (!is_digit(token[k])) { all_digits = false; break; }
        }
        if (all_digits) continue;

        out << token << '\n';
        count++;
        total_len += (long long)token.size();
    }
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        std::cerr << "Usage: " << argv[0] << " <corpus_dir> <output_file> [--stats]\n";
        return 1;
    }

    const char *corpus_dir = argv[1];
    const char *output_path = argv[2];
    bool show_stats = argc > 3 && std::string(argv[3]) == "--stats";

    auto t0 = std::chrono::high_resolution_clock::now();

    std::ofstream out(output_path);
    if (!out.is_open()) {
        std::cerr << "Cannot open output file: " << output_path << "\n";
        return 1;
    }

    DIR *dir = opendir(corpus_dir);
    if (!dir) {
        std::cerr << "Cannot open directory: " << corpus_dir << "\n";
        return 1;
    }

    long long total_tokens = 0;
    long long total_token_len = 0;
    long long total_bytes = 0;
    int file_count = 0;

    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        int name_len = (int)strlen(ent->d_name);
        if (name_len < 5) continue;
        if (strcmp(ent->d_name + name_len - 4, ".txt") != 0) continue;

        std::string path = std::string(corpus_dir) + "/" + ent->d_name;
        std::ifstream fin(path);
        if (!fin.is_open()) continue;

        std::string title, url, line;
        std::getline(fin, title);
        std::getline(fin, url);

        std::ostringstream body;
        while (std::getline(fin, line)) {
            body << line << ' ';
        }
        fin.close();

        std::string text = title + " " + body.str();
        total_bytes += (long long)text.size();

        tokenize(text, out, total_tokens, total_token_len);
        file_count++;
    }
    closedir(dir);
    out.close();

    auto t1 = std::chrono::high_resolution_clock::now();
    double elapsed_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

    if (show_stats) {
        double avg_len = total_tokens > 0 ? (double)total_token_len / total_tokens : 0;
        double kb = total_bytes / 1024.0;
        double speed = elapsed_ms > 0 ? kb / (elapsed_ms / 1000.0) : 0;

        std::cout << "Files processed: " << file_count << "\n";
        std::cout << "Total tokens:    " << total_tokens << "\n";
        std::cout << "Avg token len:   " << avg_len << "\n";
        std::cout << "Input size:      " << kb << " KB\n";
        std::cout << "Time:            " << elapsed_ms << " ms\n";
        std::cout << "Speed:           " << speed << " KB/s\n";
    }

    return 0;
}

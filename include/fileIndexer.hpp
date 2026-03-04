#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <thread>
#include <atomic>
#include <cstring>

// NOTE: MAIN TODOS
// TODO: Add for all lua configuration
// TODO: Make Optimilization

namespace fs = std::filesystem;

// =============================================================
//  FileEntry
//  Everything we know about a single source file after indexing.
//  Think of it as a file's "ID card" - path, size, content,
//  and all the symbols we pulled out of it.
// =============================================================

struct FileEntry
{
    std::string path;
    std::string name;
    std::string ext;
    std::string content;
    size_t size = 0;
    size_t lines = 0;
    fs::file_time_type lastModified;

    // NOTE: symbol -> list of line numbers it appears on
    std::unordered_map<std::string, std::vector<int>> symbolLines;

    std::vector<std::string> imports;
    std::vector<std::string> classes;
    std::vector<std::string> functions;
};

// =============================================================
//  SearchResult
//  A single hit when searching across the project.
//  Tells you exactly where something was found - file, line, col.
// =============================================================

struct SearchResult
{
    std::string filePath;
    int line = 0;
    int col = 0;
    std::string lineText;
    std::string symbol;
};

// =============================================================
//  FileGrabber
//  Walks a directory tree and returns paths to all source files.
//  Skips junk folders like .git, node_modules, build output etc.
//
//  TODO: Load allowedExts and ignoreDirs from a Lua config file
//  TODO: Respect .gitignore if present in the project root
// =============================================================

class FileGrabber
{
public:
    // TODO: Add configuration in lua
    std::unordered_set<std::string> allowedExts = {
        ".cpp", ".hpp", ".h", ".c",
        ".java", ".py", ".js", ".ts",
        ".cs", ".go", ".rs", ".kt",
        ".swift", ".rb", ".php"};

    // TODO: Add configuration in lua
    std::unordered_set<std::string> ignoreDirs = {
        ".git", ".svn", "node_modules", "__pycache__",
        "build", "target", ".vscode", ".idea", "bin", "obj"};

    // NOTE: Files larger than this are silently skipped (default 5 MB)
    size_t maxFileSize = 5 * 1024 * 1024;

    std::vector<fs::path> grab(const fs::path &rootPath)
    {
        std::vector<fs::path> result;
        if (!fs::exists(rootPath))
            return result;

        try
        {
            for (auto &entry : fs::recursive_directory_iterator(
                     rootPath,
                     fs::directory_options::skip_permission_denied))
            {
                if (entry.is_directory())
                {
                    if (ignoreDirs.count(entry.path().filename().string()))
                        continue;
                }

                if (!entry.is_regular_file())
                    continue;

                auto ext = entry.path().extension().string();
                std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

                if (!allowedExts.empty() && !allowedExts.count(ext))
                    continue;

                if (fs::file_size(entry.path()) > maxFileSize)
                    continue;

                result.push_back(entry.path());
            }
        }
        catch (...)
        {
        }

        return result;
    }
};

// =============================================================
//  FileCollector
//  Reads the actual content of each file into a FileEntry.
//  Uses multiple threads so large projects load fast.
//
//  TODO: Make thread count configurable (currently hardcoded to 4)
// =============================================================

class FileCollector
{
public:
    FileEntry collect(const fs::path &p)
    {
        FileEntry fe;
        fe.path = p.string();
        fe.name = p.filename().string();
        fe.ext = p.extension().string();

        std::ifstream f(p, std::ios::binary);
        if (!f.is_open())
            return fe;

        std::ostringstream ss;
        ss << f.rdbuf();
        fe.content = ss.str();
        fe.size = fe.content.size();
        fe.lines = std::count(fe.content.begin(), fe.content.end(), '\n') + 1;
        fe.lastModified = fs::last_write_time(p);

        return fe;
    }

    std::vector<FileEntry> collectAll(const std::vector<fs::path> &paths,
                                      int threadCount = 4)
    {
        std::vector<FileEntry> results(paths.size());
        std::atomic<size_t> idx{0};

        auto worker = [&]()
        {
            while (true)
            {
                size_t i = idx.fetch_add(1);
                if (i >= paths.size())
                    break;
                results[i] = collect(paths[i]);
            }
        };

        std::vector<std::thread> threads;
        for (int t = 0; t < threadCount; ++t)
            threads.emplace_back(worker);
        for (auto &t : threads)
            t.join();

        return results;
    }
};

// =============================================================
//  FileIndexer
//  Parses each file's content and pulls out meaningful things:
//  imports, class names, function signatures, and every symbol
//  mapped to the line numbers it appears on.
//
//  TODO: Replace the heuristic function parser with a proper
//        regex-based or AST-based approach for accuracy
// =============================================================

class FileIndexer
{
public:
    void index(FileEntry &fe)
    {
        parseImports(fe);
        parseClasses(fe);
        parseFunctions(fe);
        buildSymbolLines(fe);
    }

    void indexAll(std::vector<FileEntry> &entries)
    {
        for (auto &fe : entries)
            index(fe);
    }

private:
    // NOTE: std::string::starts_with is C++20 only.
    //       This helper does the same thing and works with C++17.
    static bool sw(const std::string &s, const char *prefix)
    {
        size_t n = std::strlen(prefix);
        return s.size() >= n && s.compare(0, n, prefix) == 0;
    }

    void parseImports(FileEntry &fe)
    {
        std::istringstream ss(fe.content);
        std::string line;
        while (std::getline(ss, line))
        {
            auto t = trim(line);
            if (sw(t, "#include") || sw(t, "import ") || sw(t, "using "))
                fe.imports.push_back(t);
        }
    }

    void parseClasses(FileEntry &fe)
    {
        std::istringstream ss(fe.content);
        std::string line;
        while (std::getline(ss, line))
        {
            auto t = trim(line);
            if (sw(t, "class ") || sw(t, "struct ") ||
                sw(t, "interface ") || sw(t, "enum "))
            {
                auto tokens = split(t, ' ');
                if (tokens.size() >= 2)
                {
                    auto name = tokens[1];
                    name = name.substr(0, name.find_first_of("{:<"));
                    if (!name.empty())
                        fe.classes.push_back(name);
                }
            }
        }
    }

    void parseFunctions(FileEntry &fe)
    {
        std::istringstream ss(fe.content);
        std::string line;
        int depth = 0;

        while (std::getline(ss, line))
        {
            auto t = trim(line);

            for (char c : t)
            {
                if (c == '{')
                    depth++;
                if (c == '}')
                    depth--;
            }

            // NOTE: Simple heuristic - a line with () at depth 0 or 1
            //       that isn't a comment or a control flow statement
            //       is probably a function signature
            bool looksLikeFunction =
                depth <= 1 &&
                t.find('(') != std::string::npos &&
                t.find(')') != std::string::npos &&
                !sw(t, "//") && !sw(t, "*") &&
                !sw(t, "if") && !sw(t, "for") &&
                !sw(t, "while") && !sw(t, "switch");

            if (looksLikeFunction)
                fe.functions.push_back(t);
        }
    }

    void buildSymbolLines(FileEntry &fe)
    {
        std::istringstream ss(fe.content);
        std::string line;
        int lineNum = 1;

        while (std::getline(ss, line))
        {
            std::string tok;
            for (char c : line)
            {
                if (std::isalnum((unsigned char)c) || c == '_')
                {
                    tok += c;
                }
                else
                {
                    // NOTE: Skip single-char tokens - they're almost never useful symbols
                    if (tok.size() >= 2)
                        fe.symbolLines[tok].push_back(lineNum);
                    tok.clear();
                }
            }

            if (tok.size() >= 2)
                fe.symbolLines[tok].push_back(lineNum);

            lineNum++;
        }
    }

    std::string trim(const std::string &s)
    {
        size_t a = s.find_first_not_of(" \t\r\n");
        size_t b = s.find_last_not_of(" \t\r\n");
        return (a == std::string::npos) ? "" : s.substr(a, b - a + 1);
    }

    std::vector<std::string> split(const std::string &s, char delim)
    {
        std::vector<std::string> out;
        std::istringstream ss(s);
        std::string tok;
        while (std::getline(ss, tok, delim))
            if (!tok.empty())
                out.push_back(tok);
        return out;
    }
};

// =============================================================
//  ProjectIndex
//  The master store for an entire project scan.
//  Holds every FileEntry and a global symbol lookup table.
//  This is the main thing you interact with from outside.
//
//  TODO: Add incremental rebuild - only re-index files that
//        have changed since the last scan (check lastModified)
//  TODO: Add fuzzy search so typos don't break lookups
// =============================================================

class ProjectIndex
{
public:
    std::vector<FileEntry> files;

    // NOTE: globalSymbols lets you instantly find every file
    //       and line where a given symbol appears
    std::unordered_map<
        std::string,
        std::vector<std::pair<std::string, std::vector<int>>>>
        globalSymbols;

    void build(const fs::path &root, int threads = 4)
    {
        files.clear();
        globalSymbols.clear();

        FileGrabber grabber;
        FileCollector collector;
        FileIndexer indexer;

        auto paths = grabber.grab(root);
        files = collector.collectAll(paths, threads);
        indexer.indexAll(files);

        for (auto &fe : files)
            for (auto &[sym, lines] : fe.symbolLines)
                globalSymbols[sym].emplace_back(fe.path, lines);
    }

    std::vector<SearchResult> search(const std::string &query,
                                     bool caseSensitive = false) const
    {
        std::vector<SearchResult> results;
        std::string q = caseSensitive ? query : toLower(query);

        for (auto &fe : files)
        {
            std::istringstream ss(fe.content);
            std::string line;
            int lineNum = 1;

            while (std::getline(ss, line))
            {
                std::string haystack = caseSensitive ? line : toLower(line);
                size_t pos = 0;

                while ((pos = haystack.find(q, pos)) != std::string::npos)
                {
                    SearchResult r;
                    r.filePath = fe.path;
                    r.line = lineNum;
                    r.col = (int)pos + 1;
                    r.lineText = line;
                    r.symbol = query;
                    results.push_back(r);
                    pos += q.size();
                }

                lineNum++;
            }
        }

        return results;
    }

    std::vector<const FileEntry *> filterByExt(const std::string &ext) const
    {
        std::vector<const FileEntry *> out;
        for (auto &fe : files)
            if (fe.ext == ext)
                out.push_back(&fe);
        return out;
    }

    // NOTE: This is an O(1) lookup - much faster than search()
    //       Use this when you know the exact symbol name
    std::vector<std::pair<std::string, std::vector<int>>>
    findSymbol(const std::string &sym) const
    {
        auto it = globalSymbols.find(sym);
        if (it != globalSymbols.end())
            return it->second;
        return {};
    }

    void printStats() const
    {
        size_t totalLines = 0, totalBytes = 0;
        for (auto &fe : files)
        {
            totalLines += fe.lines;
            totalBytes += fe.size;
        }
        printf("Files: %zu | Lines: %zu | Size: %.1f KB | Symbols: %zu\n",
               files.size(), totalLines,
               totalBytes / 1024.0,
               globalSymbols.size());
    }

private:
    std::string toLower(std::string s) const
    {
        std::transform(s.begin(), s.end(), s.begin(), ::tolower);
        return s;
    }
};

// =============================================================
//  TreeNode
//  One node in the project directory tree - either a file or
//  a folder. Folders have children, files have size and lines.
// =============================================================

struct TreeNode
{
    std::string name;
    std::string path;
    bool isDir = false;
    size_t size = 0;
    size_t lines = 0;
    std::vector<TreeNode> children;
};

// =============================================================
//  Tree helpers (internal, not exposed to Java)
//  These three functions work together to scan a directory,
//  sort it nicely, and serialize the result to JSON.
// =============================================================

// NOTE: Same list as FileGrabber - keep them in sync if you add more
static const std::unordered_set<std::string> _IGNORE_DIRS = {
    ".git", ".svn", "node_modules", "__pycache__",
    "build", "target", ".vscode", ".idea", "bin", "obj"};

// NOTE: Without this, quotes and backslashes in file paths
//       would silently corrupt the JSON output
static std::string _jsonEsc(const std::string &s)
{
    std::string o;
    for (char c : s)
    {
        if (c == '"')
            o += "\\\"";
        else if (c == '\\')
            o += "\\\\";
        else if (c == '\n')
            o += "\\n";
        else if (c == '\r')
            o += "\\r";
        else if (c == '\t')
            o += "\\t";
        else
            o += c;
    }
    return o;
}

static TreeNode _buildTree(const fs::path &root)
{
    TreeNode node;
    node.name = root.filename().string();
    node.path = root.string();
    node.isDir = fs::is_directory(root);

    if (node.isDir)
    {
        // NOTE: Skip ignored folders entirely - don't even recurse into them
        if (_IGNORE_DIRS.count(node.name))
            return node;

        try
        {
            std::vector<fs::directory_entry> entries;
            for (auto &e : fs::directory_iterator(root))
                entries.push_back(e);

            // NOTE: Folders first, then files, both alphabetically -
            //       this matches how most IDEs display the file tree
            std::sort(entries.begin(), entries.end(),
                      [](const fs::directory_entry &a, const fs::directory_entry &b)
                      {
                          if (a.is_directory() != b.is_directory())
                              return a.is_directory() > b.is_directory();
                          return a.path().filename() < b.path().filename();
                      });

            for (auto &e : entries)
            {
                auto child = _buildTree(e.path());
                if (!child.name.empty())
                    node.children.push_back(child);
            }
        }
        catch (...)
        {
        }
    }
    else
    {
        node.size = fs::file_size(root);

        std::ifstream f(root);
        if (f.is_open())
        {
            std::string line;
            while (std::getline(f, line))
                node.lines++;
        }
    }

    return node;
}

static std::string _treeToJson(const TreeNode &node, int indent = 0)
{
    std::string pad(indent * 2, ' ');
    std::ostringstream o;

    o << pad << "{\n";
    o << pad << "  \"name\": \"" << _jsonEsc(node.name) << "\",\n";
    o << pad << "  \"path\": \"" << _jsonEsc(node.path) << "\",\n";
    o << pad << "  \"isDir\": " << (node.isDir ? "true" : "false");

    if (!node.isDir)
    {
        o << ",\n";
        o << pad << "  \"size\": " << node.size << ",\n";
        o << pad << "  \"lines\": " << node.lines;
    }

    o << ",\n";
    o << pad << "  \"children\": [";

    if (!node.children.empty())
    {
        o << "\n";
        for (size_t i = 0; i < node.children.size(); i++)
        {
            o << _treeToJson(node.children[i], indent + 2);
            if (i + 1 < node.children.size())
                o << ",";
            o << "\n";
        }
        o << pad << "  ]";
    }
    else
    {
        o << "]";
    }

    o << "\n"
      << pad << "}";
    return o.str();
}

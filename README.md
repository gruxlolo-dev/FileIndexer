# FileIndexer

A fast and efficient C++ file indexing library that builds a hierarchical tree structure of your project's files and folders, complete with file metadata, advanced symbol searching, and JSON export capabilities.

## Features

- **Recursive File Tree Building**: Automatically scans and indexes entire project directories with intelligent folder ignoring
- **File Metadata Extraction**: Captures file sizes, line counts, and last modification times
- **Advanced Symbol Indexing**: Extracts and maps all symbols (functions, classes, variables) to their line numbers
- **Multi-threaded Collection**: Parallel file reading for blazing-fast indexing of large projects
- **Smart Parsing**: Automatically parses imports, classes, functions, and symbols from source code
- **Global Symbol Lookup**: O(1) symbol search across your entire project
- **Fuzzy Text Search**: Case-sensitive or case-insensitive search throughout all files
- **JSON Export**: Converts the file tree structure to JSON format
- **Error Handling**: Robust exception handling for file system access issues
- **Cross-Platform Support**: Works on Windows and Unix-like systems
- **Configurable File Types**: Support for C++, Java, Python, JavaScript, TypeScript, C#, Go, Rust, Kotlin, Swift, Ruby, and PHP
- **DLL Export**: Designed as a dynamic library with C-linkage for easy integration

## Installation

1. Clone or download this repository
2. Include `fileIndexer.hpp` in your project
3. Compile with your C++ compiler (C++17 or higher required)
4. Link against the compiled library

## Core Classes

### FileEntry
Represents a single indexed file with all its metadata and parsed content.

```cpp
struct FileEntry {
    std::string path;
    std::string name;
    std::string ext;
    std::string content;
    size_t size;
    size_t lines;
    fs::file_time_type lastModified;
    
    // Symbol -> line numbers mapping
    std::unordered_map<std::string, std::vector<int>> symbolLines;
    
    std::vector<std::string> imports;
    std::vector<std::string> classes;
    std::vector<std::string> functions;
};
```

### SearchResult
Represents a single search match with location information.

```cpp
struct SearchResult {
    std::string filePath;
    int line;
    int col;
    std::string lineText;
    std::string symbol;
};
```

### TreeNode
Represents a node in the directory tree (file or folder).

```cpp
struct TreeNode {
    std::string name;
    std::string path;
    bool isDir;
    size_t size;         // For files only
    size_t lines;        // For files only
    std::vector<TreeNode> children;  // For folders only
};
```

## API Reference

### ProjectIndex - Main API Class

#### 1. Build Index from Directory

```cpp
void build(const fs::path &root, int threads = 4)
```

Scans a directory, collects all source files, and indexes them.

**Parameters:**
- `root`: Path to the root directory to scan
- `threads`: Number of worker threads for parallel file collection (default: 4)

**Example:**
```cpp
#include "fileIndexer.hpp"
#include <iostream>

int main() {
    ProjectIndex index;
    index.build("C:\\MyProject", 4);
    index.printStats();
    
    return 0;
}
```

**Output:**
```
Files: 42 | Lines: 15837 | Size: 1024.5 KB | Symbols: 3847
```

#### 2. Search Text Throughout Project

```cpp
std::vector<SearchResult> search(const std::string &query, 
                                 bool caseSensitive = false) const
```

Searches for text across all indexed files.

**Parameters:**
- `query`: Text to search for
- `caseSensitive`: Whether search should be case-sensitive (default: false)

**Returns:** Vector of SearchResult objects

**Example:**
```cpp
ProjectIndex index;
index.build("C:\\MyProject");

// Search for a function name
auto results = index.search("myFunction");

for (auto &r : results) {
    std::cout << r.filePath << ":" << r.line << ":" << r.col << "\n"
              << "  " << r.lineText << "\n";
}
```

**Output:**
```
C:\MyProject\src\main.cpp:42:15
  void myFunction() { /* ... */ }
C:\MyProject\include\utils.h:18:10
  extern void myFunction();
```

#### 3. Find Symbol by Exact Name

```cpp
std::vector<std::pair<std::string, std::vector<int>>> 
findSymbol(const std::string &sym) const
```

Fast O(1) lookup for a symbol across the project. Returns all files and line numbers where the symbol appears.

**Parameters:**
- `sym`: Exact symbol name to find

**Returns:** Vector of pairs (filePath, lineNumbers)

**Example:**
```cpp
ProjectIndex index;
index.build("C:\\MyProject");

// Find all occurrences of a symbol
auto symbols = index.findSymbol("DatabaseConnection");

for (auto &[filePath, lines] : symbols) {
    std::cout << "Found in: " << filePath << " at lines: ";
    for (int line : lines) {
        std::cout << line << " ";
    }
    std::cout << "\n";
}
```

**Output:**
```
Found in: C:\MyProject\include\db.h at lines: 5 42 58 
Found in: C:\MyProject\src\db.cpp at lines: 12 45 89 102
```

#### 4. Filter Files by Extension

```cpp
std::vector<const FileEntry *> filterByExt(const std::string &ext) const
```

Get all files with a specific extension.

**Parameters:**
- `ext`: File extension (e.g., ".cpp", ".h")

**Returns:** Vector of pointers to FileEntry objects

**Example:**
```cpp
ProjectIndex index;
index.build("C:\\MyProject");

// Find all C++ source files
auto cppFiles = index.filterByExt(".cpp");

std::cout << "Found " << cppFiles.size() << " C++ files:\n";
for (auto *fe : cppFiles) {
    std::cout << fe->name << " (" << fe->lines << " lines, " 
              << fe->size << " bytes)\n";
}
```

**Output:**
```
Found 12 C++ files:
main.cpp (245 lines, 8192 bytes)
utils.cpp (512 lines, 16384 bytes)
database.cpp (1024 lines, 32768 bytes)
```

#### 5. Print Project Statistics

```cpp
void printStats() const
```

Display a quick summary of the indexed project.

**Example:**
```cpp
ProjectIndex index;
index.build("C:\\MyProject");
index.printStats();
```

**Output:**
```
Files: 42 | Lines: 15837 | Size: 1024.5 KB | Symbols: 3847
```

### FileGrabber - Directory Scanner

```cpp
class FileGrabber {
public:
    std::unordered_set<std::string> allowedExts;
    std::unordered_set<std::string> ignoreDirs;
    size_t maxFileSize = 5 * 1024 * 1024;  // 5 MB
    
    std::vector<fs::path> grab(const fs::path &rootPath);
};
```

**Supported Extensions:**
- C/C++: `.cpp`, `.hpp`, `.h`, `.c`
- Java: `.java`
- Python: `.py`
- JavaScript/TypeScript: `.js`, `.ts`
- C#: `.cs`
- Go: `.go`
- Rust: `.rs`
- Kotlin: `.kt`
- Swift: `.swift`
- Ruby: `.rb`
- PHP: `.php`

**Ignored Directories:**
- `.git`, `.svn`
- `node_modules`
- `__pycache__`
- `build`, `target`
- `.vscode`, `.idea`
- `bin`, `obj`

**Example:**
```cpp
FileGrabber grabber;
grabber.maxFileSize = 10 * 1024 * 1024;  // 10 MB limit
auto files = grabber.grab("C:\\MyProject");

std::cout << "Found " << files.size() << " source files\n";
```

### FileCollector - File Content Reader

```cpp
class FileCollector {
public:
    FileEntry collect(const fs::path &p);
    std::vector<FileEntry> collectAll(const std::vector<fs::path> &paths,
                                      int threadCount = 4);
};
```

Reads file contents and calculates metadata.

**Example:**
```cpp
FileCollector collector;
std::vector<fs::path> paths = {/* ... */};

// Multi-threaded collection
auto entries = collector.collectAll(paths, 8);

for (auto &entry : entries) {
    std::cout << entry.name << ": " << entry.size << " bytes, "
              << entry.lines << " lines\n";
}
```

### FileIndexer - Symbol Parser

```cpp
class FileIndexer {
public:
    void index(FileEntry &fe);
    void indexAll(std::vector<FileEntry> &entries);
};
```

Parses file content and extracts:
- Imports/includes
- Class definitions
- Function signatures
- All symbols with line mappings

**Example:**
```cpp
FileIndexer indexer;
FileEntry entry = collector.collect("example.cpp");

indexer.index(entry);

std::cout << "Classes: ";
for (auto &cls : entry.classes) {
    std::cout << cls << " ";
}
std::cout << "\n";

std::cout << "Functions: ";
for (auto &fn : entry.functions) {
    std::cout << fn << " ";
}
std::cout << "\n";

std::cout << "Symbols:\n";
for (auto &[sym, lines] : entry.symbolLines) {
    std::cout << "  " << sym << ": ";
    for (int line : lines) {
        std::cout << line << " ";
    }
    std::cout << "\n";
}
```

### Tree Building - JSON Export

```cpp
TreeNode _buildTree(const fs::path &root)
std::string _treeToJson(const TreeNode &node, int indent = 0)
```

Creates a directory tree representation and converts it to JSON.

**Example:**
```cpp
// Build the tree
TreeNode root = _buildTree("C:\\MyProject");

// Convert to JSON
std::string json = _treeToJson(root);
std::cout << json << "\n";
```

**JSON Output:**
```json
{
  "name": "MyProject",
  "path": "C:\\MyProject",
  "isDir": true,
  "children": [
    {
      "name": "src",
      "path": "C:\\MyProject\\src",
      "isDir": true,
      "children": [
        {
          "name": "main.cpp",
          "path": "C:\\MyProject\\src\\main.cpp",
          "isDir": false,
          "size": 8192,
          "lines": 245,
          "children": []
        }
      ]
    },
    {
      "name": "include",
      "path": "C:\\MyProject\\include",
      "isDir": true,
      "children": []
    }
  ]
}
```

## Complete Usage Examples

### Example 1: Full Project Analysis

```cpp
#include "fileIndexer.hpp"
#include <iostream>

int main() {
    // Create and build the index
    ProjectIndex index;
    index.build("C:\\MyProject", 8);
    
    // Print statistics
    index.printStats();
    
    // Search for a function
    auto results = index.search("processData");
    std::cout << "\nFound " << results.size() << " matches:\n";
    for (auto &r : results) {
        std::cout << r.filePath << ":" << r.line << " - " << r.lineText << "\n";
    }
    
    return 0;
}
```

### Example 2: Symbol Analysis

```cpp
#include "fileIndexer.hpp"
#include <iostream>

int main() {
    ProjectIndex index;
    index.build("C:\\MyProject");
    
    // Find all occurrences of a symbol
    auto occurrences = index.findSymbol("MyClass");
    
    std::cout << "Symbol 'MyClass' appears in:\n";
    for (auto &[file, lines] : occurrences) {
        std::cout << "  " << file << " at lines: ";
        for (int line : lines) {
            std::cout << line << " ";
        }
        std::cout << "\n";
    }
    
    return 0;
}
```

### Example 3: File Type Analysis

```cpp
#include "fileIndexer.hpp"
#include <iostream>

int main() {
    ProjectIndex index;
    index.build("C:\\MyProject");
    
    // Analyze C++ files
    auto cppFiles = index.filterByExt(".cpp");
    size_t totalLines = 0, totalSize = 0;
    
    for (auto *fe : cppFiles) {
        totalLines += fe->lines;
        totalSize += fe->size;
        std::cout << fe->name << ": " << fe->lines << " lines\n";
    }
    
    std::cout << "\nC++ Summary:\n";
    std::cout << "Files: " << cppFiles.size() << "\n";
    std::cout << "Total Lines: " << totalLines << "\n";
    std::cout << "Total Size: " << totalSize / 1024 << " KB\n";
    
    return 0;
}
```

### Example 4: Directory Tree Export

```cpp
#include "fileIndexer.hpp"
#include <iostream>
#include <fstream>

int main() {
    // Build directory tree
    TreeNode root = _buildTree("C:\\MyProject");
    
    // Convert to JSON
    std::string json = _treeToJson(root);
    
    // Save to file
    std::ofstream file("project_tree.json");
    file << json;
    file.close();
    
    std::cout << "Tree exported to project_tree.json\n";
    
    return 0;
}
```

## Performance Tips

1. **Use appropriate thread count**: Match your CPU cores with the threads parameter
```cpp
index.build("C:\\MyProject", std::thread::hardware_concurrency());
```

2. **Adjust file size limit**: Large files slow down indexing
```cpp
FileGrabber grabber;
grabber.maxFileSize = 2 * 1024 * 1024;  // 2 MB
```

3. **Use findSymbol for exact matches**: It's O(1) vs O(n) for search
```cpp
auto exact = index.findSymbol("FunctionName");      // Fast!
auto fuzzy = index.search("FunctionName");           // Slower
```

## TODO / Future Improvements

- [ ] Load configuration from Lua config file
- [ ] Performance optimizations
- [ ] Replace heuristic parsers with regex-based or AST-based parsing
- [ ] Add incremental rebuild (only re-index changed files)
- [ ] Add fuzzy search with typo tolerance
- [ ] Support for .gitignore files
- [ ] Respect .gitignore patterns automatically

## Requirements

- C++17 or later
- Standard C++ library with filesystem support
- On Windows: Visual Studio 2017+ or MinGW
- On Unix-like systems: GCC 8+ or Clang 8+

## License

This project is licensed under the GNU General Public License v3.0. See [LICENSE.md](LICENSE.md) for details.

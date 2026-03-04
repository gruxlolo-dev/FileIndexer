#include "fileIndexer.hpp" // include the header file that contains the definitions of TreeNode, FileEntry, SearchResult, and FileGrabber
#include <iostream>

static std::string _tree_buffer; // required or crashes when returning c_str() from a temporary string

const char* search(const char* project_path) {
    // trying code
    try
    {
        // build the file tree starting from the given project path and convert it to JSON format
        TreeNode root = _buildTree(fs::path(project_path));
        _tree_buffer = _treeToJson(root);
    }
    // catching error
    catch (...)
    {
        _tree_buffer = "{\"error\": \"Failed to scan project\"}";

    }
    return _tree_buffer.c_str(); // returning pointer to internal buffer, which is safe as long as we don't modify it until the caller is done with it
}

int main() {
    search("C:\\EXAMPLE\\PROJECT"); // fill in there your path to the project or other.
}
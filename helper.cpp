#include "fileIndexer.hpp"
#include <iostream>

#ifdef _WIN32
#define HELPER extern "C" __declspec(dllexport)
#else
#define HELPER extern "C"
#endif

static std::string _tree_buffer;

/*
    This function recursively builds a tree of the project files and folders starting from the given root path.
    It returns a TreeNode structure representing the file system hierarchy, including file sizes and line counts
    for each file. It also handles exceptions that may occur during file system access.
*/
HELPER const char *_FILEINDEXER_get_project_files_and_folders(const char *project_path)
{
    try
    {
        TreeNode root = _buildTree(fs::path(project_path));
        _tree_buffer = _treeToJson(root);
    }
    catch (...)
    {
        _tree_buffer = "{\"error\": \"Failed to scan project\"}";

    }
    return _tree_buffer.c_str();
}

/*
    This function searches for a specific item (e.g., symbol, class, function) within a given file.
    It returns a JSON string containing the search results, including line numbers and context for each match.
    The actual search logic is not implemented here and should be defined based on the indexing data available.
*/

// TODO : Implement this function 
HELPER const char *_FILEINDEXER_search_file(const char *filePath, const char *itemName)
{
    try 
    {
        
    }
    catch (...) 
    {

    }
}

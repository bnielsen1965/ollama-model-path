#ifndef OLLAMA_PATHS_H
#define OLLAMA_PATHS_H

#include <stdio.h>

#if defined(_WIN32) || defined(_WIN64)
    #define OLLAMA_MODELS "C:\\Users\\%USERNAME%\\.ollama\\models\\"
    #define OLLAMA_MANIFESTS_PATH "manifests\\registry.ollama.ai\\library"
    #define OLLAMA_BLOBS_PATH "blobs"
    #define PATH_SEP_CHAR '\\'
#elif __APPLE__
    #define OLLAMA_MODELS "/usr/local/share/ollama/models/"
    #define OLLAMA_MANIFESTS_PATH "manifests/registry.ollama.ai/library"
    #define OLLAMA_BLOBS_PATH "blobs"
    #define PATH_SEP_CHAR '/'
#else
    #define OLLAMA_MODELS "/usr/share/ollama/models/"
    #define OLLAMA_MANIFESTS_PATH "manifests/registry.ollama.ai/library"
    #define OLLAMA_BLOBS_PATH "blobs"
    #define PATH_SEP_CHAR '/'
#endif

/**
 * @brief Standard locations for Ollama data.
 * These are used if no specific environment variables are set.
 */
typedef struct {
    char manifest_dir[PATH_MAX];
    char blob_dir[PATH_MAX];
} OllamaConfig;

// Determine configuration based on OS and environment
OllamaConfig get_config();

#endif // OLLAMA_PATHS_H

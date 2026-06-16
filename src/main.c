#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <limits.h>
#include "cJSON.h"
#include "ollama_paths.h"

/**
* Construct a path to a blob based on its hash and the base directory.
*
* The hash may contain colons which are replaced with hyphens for filesystem compatibility.
* The result is newly allocated and must be freed by the caller.
*
* @param hash The raw hash from the manifest (e.g., "abc:123").
* @param base_dir The base directory for blobs.
* @return A newly allocated path string, or NULL if construction fails.
*/
char* construct_blob_path(const char* hash, const char* base_dir) {
    if (!hash || !base_dir) return NULL;

    if (strlen(base_dir) + strlen(hash) + 1 > PATH_MAX) {
        fprintf(stderr, "Path for %s is too long.\n", hash);
        return NULL;
    }
    
    // Create a copy of the hash to modify it (replacing colons with hyphens)
    char *temp_hash = strdup(hash);
    if (!temp_hash) return NULL;

    char *colon = strchr(temp_hash, ':');
    if (colon) {
        *colon = '-';
    }

    char* result = calloc(PATH_MAX, sizeof(char));
    if (!result) {
        free(temp_hash);
        return NULL;
    }

    snprintf(result, PATH_MAX, "%s%c%s", base_dir, PATH_SEP_CHAR, temp_hash);

    free(temp_hash);
    return result;
}


/**
 * Extract the model digest from a manifest JSON object.
 *
 * This function iterates through the layers of the manifest, finds the layer with
 * mediaType "application/vnd.ollama.image.model", and returns a newly allocated
 * string containing the digest. The result must be freed by the caller.
 * If no such layer exists or if the digest is missing, it returns NULL.
 */
char *extract_manifest_digest(cJSON* root) {
    if (root == NULL) return NULL;

    cJSON* layers = cJSON_GetObjectItem(root, "layers");
    if (layers && layers->type == cJSON_Array) {
        for (cJSON* layer = layers->child; layer != NULL; layer = layer->next) {
            cJSON* media_type = cJSON_GetObjectItem(layer, "mediaType");
            if (media_type && media_type->valuestring &&
                strcmp(media_type->valuestring, "application/vnd.ollama.image.model") == 0) {
                cJSON* digest_item = cJSON_GetObjectItem(layer, "digest");
                if (digest_item && digest_item->valuestring) {
                    char *hash = strdup(digest_item->valuestring);
                    return hash;
                }
            }
        }
    }
    return NULL;
}

/**
 * Read the entire content of a file into a newly allocated string.
 *
 * This function opens the specified file, determines its size, allocates
 * sufficient memory (including a null terminator), and reads the content.
 * The caller is responsible for freeing the returned pointer.
 *
 * @param path The filesystem path to the file.
 * @return A pointer to the string containing the file contents, or NULL if
 *         the file cannot be opened or memory cannot be allocated.
 */
char* read_file_to_string(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) {
        return NULL;
    }

    fseek(f, 0, SEEK_END);
    long file_size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (file_size < 0) {
        fclose(f);
        return NULL;
    }

    char* content = malloc(file_size + 1);
    if (!content) {
        fclose(f);
        return NULL;
    }

    size_t read_size = fread(content, 1, file_size, f);
    content[read_size] = '\0';
    fclose(f);

    return content;
}

/**
 * Process all manifests in the given directory and print the corresponding blob paths.
 *
 * This function iterates through each manifest file, extracts its digest, and
 * prints a summary of the model name, entry name, and the path to its blob.
 *
 * @param manifest_dir The path to the directory containing manifests.
 * @param blob_base_dir The base path for blob storage.
 */
void process_manifests(const char* manifest_dir, const char* blob_base_dir) {
    DIR* models_dir = opendir(manifest_dir);
    if (!models_dir) {
        perror("Failed to open manifests directory");
        return;
    }

    // loop through directory entries looking for model paths
    struct dirent* model_entry;
    while ((model_entry = readdir(models_dir)) != NULL) {
        // Skip "." and ".."
        if (strcmp(model_entry->d_name, ".") == 0 || strcmp(model_entry->d_name, "..") == 0) {
            continue;
        }
        // skip if not a manifest model directory
        if (model_entry->d_type != DT_DIR) {
            continue;
        }

        if (strlen(manifest_dir) + strlen(model_entry->d_name) + 1 > PATH_MAX) {
            fprintf(stderr, "Path for %s is too long.\n", model_entry->d_name);
            continue;
        }
        char model_path[PATH_MAX];
        snprintf(model_path, PATH_MAX, "%s%c%s", manifest_dir, PATH_SEP_CHAR, model_entry->d_name);
        DIR* model_dir = opendir(model_path);
        if (!model_dir) {
            perror("Failed to open manifest model directory");
            continue;
        }

        // loop through manifest model files
        struct dirent* entry;
        while ((entry = readdir(model_dir)) != NULL) {
            // Skip "." and ".."
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
                continue;
            }
            // skip if not a manifest model directory
            if (entry->d_type == DT_DIR) {
                continue;
            }
            
            if (strlen(model_path) + strlen(entry->d_name) + 1 > PATH_MAX) {
                fprintf(stderr, "Path for %s is too long.\n", entry->d_name);
                continue;
            }
            char path[PATH_MAX];
            snprintf(path, PATH_MAX, "%s%c%s", model_path, PATH_SEP_CHAR, entry->d_name);

            char* content = read_file_to_string(path);
            if (!content) {
                continue;
            }

            // Parse the JSON and extract the digest from the model layer
            char *hash = NULL;
            cJSON* root = cJSON_ParseWithOpts(content, NULL, false);
            if (root != NULL) {
                hash = extract_manifest_digest(root);
                cJSON_Delete(root);
            }

            free(content);

            if (hash != NULL) {
                char* blob_path = construct_blob_path(hash, blob_base_dir);
                if (blob_path != NULL) {
                    printf("%s:%s %s\n", model_entry->d_name, entry->d_name, blob_path);
                    free(blob_path);
                }
                free(hash);
            }

        }
    }
    closedir(models_dir);
}

/**
 * Search for a specific model in the manifests directory and return its blob hash.
 *
 * @param manifest_dir The path to the manifests directory
 * @param blob_base_dir The base path for blob storage
 * @param model_name The name of the model to search for (e.g., "llama2")
 * @return The blob hash if found, or NULL if not found
 */

char* find_model_blob_path(const char* manifest_dir, const char* blob_base_dir, const char* model_name) {
    char *hash = NULL;
    DIR* manifests_dir = opendir(manifest_dir);
    if (!manifests_dir) {
        fprintf(stderr, "Failed to open manifests directory: %s\n", manifest_dir);
        return NULL;
    }

    // use ':' delimiter to find model file name from model_name
    char* model_file = strchr(model_name, ':');
    if (!model_file) {
        fprintf(stderr, "Invalid model name %s, expected a name with a : delimiter, i.e. llama3.1:4b\n", model_name);
        return NULL;
    }
    model_file[0] = '\0';
    model_file += 1;

    struct dirent* manifest_entry;
    while ((manifest_entry = readdir(manifests_dir)) != NULL) {
        // Skip "." and ".."
        if (strcmp(manifest_entry->d_name, ".") == 0 || strcmp(manifest_entry->d_name, "..") == 0) {
            continue;
        }

        // check for model_name match
        if (strncmp(model_name, manifest_entry->d_name, PATH_MAX)) {
            continue;
        }

        char model_path[PATH_MAX];
        snprintf(model_path, PATH_MAX, "%s%c%s", manifest_dir, PATH_SEP_CHAR, manifest_entry->d_name);
        DIR* model_dir = opendir(model_path);
        if (!model_dir) {
            continue;
        }

        // Look for the manifest.json file
        struct dirent* entry;
        while ((entry = readdir(model_dir)) != NULL) {
            if (strcmp(entry->d_name, model_file) == 0) {
                char manifest_path[PATH_MAX * 2];
                snprintf(manifest_path, PATH_MAX * 2, "%s%c%s", model_path, PATH_SEP_CHAR, entry->d_name);

                char* content = read_file_to_string(manifest_path);
                if (!content) {
                    continue;
                }

                // Parse JSON to extract the model name from the manifest
                cJSON* root = cJSON_ParseWithOpts(content, NULL, false);
                if (root != NULL) {
                    hash = extract_manifest_digest(root);
                    cJSON_Delete(root);
                }
            }
        }
        closedir(model_dir);
    }
    closedir(manifests_dir);

    if (hash != NULL) {
        char* blob_path = construct_blob_path(hash, blob_base_dir);
        if (blob_path != NULL) {
            free(hash);
            return blob_path;
        }
    }

    fprintf(stderr, "Model '%s:%s' not found in manifests.\n", model_name, model_file);
    return NULL;
}

/**
 * Retrieve the system configuration for paths.
 *
 * This function determines and validates the base directories for manifests and
 * blobs by checking environment variables followed by default values.
 *
 * @return An OllamaConfig structure containing the validated paths.
 */
OllamaConfig get_config() {
    OllamaConfig config;
    // populate the base path
    char* env = getenv("OLLAMA_MODELS");
    if (env) {
        size_t len = strlen(env);
        // validate size of path from environment variable
        if (len >= PATH_MAX) {
            fprintf(stderr, "Fatal error, OLLAMA_MODELS path is too long.\n");
            exit(1);
        }
        // copy base path into config
        snprintf(config.manifest_dir, PATH_MAX, "%s", env);
        snprintf(config.blob_dir, PATH_MAX, "%s", env);

        // ensure ends with separator
        if (len > 0 && env[len - 1] != PATH_SEP_CHAR) {
            if (len + 1 > PATH_MAX) {
                fprintf(stderr, "Fatal error, OLLAMA_MODELS path is too long.\n");
                exit(1);
            }
            config.manifest_dir[len] = PATH_SEP_CHAR;
            config.manifest_dir[len + 1] = '\0';
            config.blob_dir[len] = PATH_SEP_CHAR;
            config.blob_dir[len + 1] = '\0';
        }
    } else {
        snprintf(config.manifest_dir, PATH_MAX, "%s", OLLAMA_MODELS);
        snprintf(config.blob_dir, PATH_MAX, "%s", OLLAMA_MODELS);
    }

    // validate path appends don't overflow
    if (strlen(config.manifest_dir) + strlen(OLLAMA_MANIFESTS_PATH) > PATH_MAX ||
        strlen(config.blob_dir) + strlen(OLLAMA_BLOBS_PATH) > PATH_MAX) {
        fprintf(stderr, "Fatal error, OLLAMA_MODELS path is too long.\n");
        exit(1);
    }

    // append paths
    strncat(config.manifest_dir, OLLAMA_MANIFESTS_PATH, PATH_MAX - strlen(config.manifest_dir));
    strncat(config.blob_dir, OLLAMA_BLOBS_PATH, PATH_MAX - strlen(config.blob_dir));
    
    return config;
}

/**
 * Main entry point for the application.
 *
 * Parses command line arguments, loads configuration, and either searches for a
 * specific model or processes all manifest files in the system.
 *
 * @param argc The number of command-line arguments.
 * @param argv The array of command-line argument strings.
 * @return Returns 0 on success, or 1 if an error occurs.
 */
int main(int argc, char** argv) {
    const char* model_name = NULL;

    // Parse command line arguments for -m option
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-m") == 0 && i + 1 < argc) {
            model_name = argv[++i];
            break;
        }
    }

    OllamaConfig config = get_config();

    // If -m flag was provided, search for that specific model
    if (model_name != NULL) {
        char* blob_path = find_model_blob_path(config.manifest_dir, config.blob_dir, model_name);
        printf("%s\n", blob_path);
        if (blob_path) {
            free(blob_path);
            return 0;
        }
        return 1;
    }

    fprintf(stderr, "Scanning manifests in: %s\n", config.manifest_dir);
    process_manifests(config.manifest_dir, config.blob_dir);
    return 0;
}

# ollama-model-path

A command-line utility designed to resolve and retrieve paths for Ollama models by mapping manifest definitions to their corresponding storage blobs.

## Overview

After experimenting with various LLMs in Ollama you will end up with several large blobs in your Ollama storage path. Many of these models can be used in llama.cpp as well but you first need to read the Ollama manifest files to determine which Ollama blob is the desired LLM in storage.

As an experiment with claude code and various models running on a Radeon RX 7700 XT with 12GB of VRAM the ollama_path utility was developed.

Ollama stores model data using a two-tiered system:
1.  **Manifests**: JSON files containing metadata about the model (e.g., name, size, layers).
2.  **Blobs**: The actual large binary files, stored with unique identifiers (hashes) as filenames.

The `ollama_path` tool bridges this gap by parsing a manifest's contents to identify the specific hash of the model layer and calculating its absolute path on disk.

## Features

- **Manifest Parsing**: Automatically parses JSON manifests to find the correct entry for a given model name.
- **Automated Resolution**: Maps the internal digest from the manifest to the local filesystem structure.
- **Configuration Management**: Supports environment variables to define search paths.
- **Digest Normalization**: Handles internal naming conventions (e.g., converting colons in hashes to hyphens) to match standard file system expectations.

## Usage

### Basic Scan
To list all available models and their corresponding blob locations:
```bash
./ollama_model_path
```

### Specific Model Lookup
To find the specific path for a named model (e.g., "llama3.1:8b"):
```bash
./ollama_model_path -m llama3.1:8b
```


The tool uses the following environment variables to determine where it should look for data. If not set, it defaults to standard paths (or values defined in `ollama_paths.h`).

| Variable | Description |
| --- | --- |
| `OLLAMA_MODELS` | The base directory containing both manifest and blob data. |

## Technical Details

The utility performs the following operations:
1.  Loads configuration from environment variables or defaults.
2.  Iterates through manifest directories to identify model folders.
3.  Parses manifest JSON files using `cJSON`.
4.  Extracts the `digest` field from the appropriate layer (`application/vnd.ollama.image.model`).
5.  Normalizes the digest string for filesystem compatibility.
6.  Outputs a formatted string: `Model_Name Path_to_Blob`.


## Requirements
- C compiler (e.g., GCC or Clang)


## Example use cases

You can also use `ollama_path` to generate a summary of all models and their sizes. The following script parses the output of `./ollama_path` to create a formatted table:

```bash
#!/bin/bash
# Usage: ./list_sizes.sh

# export the path to the ollama models
export OLLAMA_MODELS="${OLLAMA_MODELS:-"$HOME/.ollama/models"}"

echo "Model Name | Size"
echo "-----------|-----"
./ollama_path | while read -r line; do
    # The tool outputs in the format: ModelName:EntryName PathToBlob
    # We extract the model name (before the first space) and the path (the last field).
    model_info=$(echo "$line" | cut -d' ' -f1)
    blob_path=$(echo "$line" | awk '{print $NF}')

    if [ -n "$blob_path" ] && [ -f "$blob_path" ]; then
        size=$(du -h "$blob_path" | cut -f1)
        printf "%-20s | %s\n" "$model_info" "$size"
    fi
done
```


You can use `ollama_path` in scripts to automate the process of locating and copying model blobs. For example, the following script takes a model name as an argument and copies its blob to a specified directory:

```bash
#!/bin/bash
# Usage: ./copy_model.sh <model_name> <destination_dir>

MODEL=$1
DEST_DIR=$2

# export the path to the ollama models
export OLLAMA_MODELS="${OLLAMA_MODELS:-"$HOME/.ollama/models"}"

if [ -z "$MODEL" ] || [ -z "$DEST_DIR" ]; then
    echo "Usage: $0 <model_name> <destination_dir>"
    exit 1
fi

echo "$MODEL"
./ollama_path -m "$MODEL"

# Get the blob path from ollama_path.
# The tool outputs in the format: ModelName:EntryName PathToBlob
BLOB_PATH=$(./ollama_path -m "$MODEL" | awk '{print $NF}')

if [ -z "$BLOB_PATH" ]; then
    echo "Error: Could not find blob path for $MODEL"
    exit 1
fi

# Create a safe filename by replacing colons with dashes
FILENAME=$(echo "$MODEL" | sed 's/:/-/g')

cp "$BLOB_PATH" "$DEST_DIR/$FILENAME"
echo "Successfully copied $MODEL to $DEST_DIR/$FILENAME"
```

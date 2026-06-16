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

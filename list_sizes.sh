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

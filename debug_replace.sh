#!/bin/bash

echo "Creating test file..."
mkdir -p test/test_data
echo "Hello World" > test/test_data/simple.txt
echo "Original content:"
cat test/test_data/simple.txt

echo -e "\nRunning replace_by_content command..."
./jsondo -f test_simple_replace.json

echo -e "\nContent after replacement:"
cat test/test_data/simple.txt
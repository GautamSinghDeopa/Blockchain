#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdint.h>

//HASHING FUNCTIONS 

#define SHA256_BLOCK_SIZE 32

void sha256(const char* input, unsigned char* output) 
{

    unsigned long hash = 5381;
    int c;
    const char* str = input;
    while ((c = *str++))
        hash = ((hash << 5) + hash) + c;

    snprintf((char*)output, SHA256_BLOCK_SIZE * 2 + 1, "%016lx", hash);
}

void calculate_block_hash(const char* prev_hash, const char* data,long timestamp, int nonce, unsigned char* output) 
{
    char buffer[1024];
    snprintf(buffer, sizeof(buffer), "%s%s%ld%d", prev_hash, data, timestamp, nonce);
    sha256(buffer, output);
}

//MERKLE TREE IMPLEMENTATION 

typedef struct Transaction 
{
    char data[256];
    struct Transaction* next;
} Transaction;

typedef struct MerkleNode 
{
    char hash[SHA256_BLOCK_SIZE * 2 + 1];
    struct MerkleNode* left;
    struct MerkleNode* right;
} MerkleNode;

Transaction* create_transaction(const char* data) 
{
    Transaction* tx = (Transaction*)malloc(sizeof(Transaction));
    strncpy(tx->data, data, sizeof(tx->data) - 1);
    tx->data[sizeof(tx->data) - 1] = '\0';
    tx->next = NULL;
    return tx;
}

void hash_transaction(const Transaction* tx, char* output) 
{
    sha256(tx->data, (unsigned char*)output);
}

MerkleNode* create_merkle_node(const char* hash) 
{
    MerkleNode* node = (MerkleNode*)malloc(sizeof(MerkleNode));
    strncpy(node->hash, hash, sizeof(node->hash) - 1);
    node->hash[sizeof(node->hash) - 1] = '\0';
    node->left = NULL;
    node->right = NULL;
    return node;
}

MerkleNode* build_merkle_tree(Transaction* transactions) 
{
    if (!transactions) return NULL;
    MerkleNode** leaves = NULL;
    int count = 0;
    Transaction* current = transactions;
    
    while (current) 
    {
        count++;
        current = current->next;
    }
    leaves = (MerkleNode**)malloc(count * sizeof(MerkleNode*));
    current = transactions;
    for (int i = 0; i < count; i++) {
        char hash[SHA256_BLOCK_SIZE * 2 + 1];
        hash_transaction(current, hash);
        leaves[i] = create_merkle_node(hash);
        current = current->next;
    }

    while (count > 1) 
    {
        int new_count = (count + 1) / 2;
        MerkleNode** new_level = (MerkleNode**)malloc(new_count * sizeof(MerkleNode*));
        
        for (int i = 0; i < new_count; i++) 
        {
            int left_idx = i * 2;
            int right_idx = left_idx + 1;
            
            if (right_idx < count) 
            {
                char combined[512];
                snprintf(combined, sizeof(combined), "%s%s",leaves[left_idx]->hash, leaves[right_idx]->hash);
                char new_hash[SHA256_BLOCK_SIZE * 2 + 1];
                sha256(combined, (unsigned char*)new_hash);
                
                new_level[i] = create_merkle_node(new_hash);
                new_level[i]->left = leaves[left_idx];
                new_level[i]->right = leaves[right_idx];
            } 
            else 
            {
                char combined[512];
                snprintf(combined, sizeof(combined), "%s%s",leaves[left_idx]->hash, leaves[left_idx]->hash);
                char new_hash[SHA256_BLOCK_SIZE * 2 + 1];
                sha256(combined, (unsigned char*)new_hash);
                
                new_level[i] = create_merkle_node(new_hash);
                new_level[i]->left = leaves[left_idx];
                new_level[i]->right = NULL;
            }
        }
        free(leaves);
        leaves = new_level;
        count = new_count;
    }
    MerkleNode* root = leaves[0];
    free(leaves);
    return root;
}

// BLOCK IMPLEMENTATION

typedef struct Block 
{
    int index;
    long timestamp;
    char previous_hash[SHA256_BLOCK_SIZE * 2 + 1];
    char hash[SHA256_BLOCK_SIZE * 2 + 1];
    Transaction* transactions;
    MerkleNode* merkle_root;
    int nonce;
    int difficulty;
    struct Block* next;
} Block;

Block* create_genesis_block() 
{
    Block* genesis = (Block*)malloc(sizeof(Block));
    genesis->index = 0;
    genesis->timestamp = time(NULL);
    strcpy(genesis->previous_hash, "0");
    genesis->transactions = NULL;
    genesis->nonce = 0;
    genesis->difficulty = 2;
    genesis->next = NULL;
    
    Transaction* genesis_tx = create_transaction("Genesis Block");
    genesis->transactions = genesis_tx;
    genesis->merkle_root = build_merkle_tree(genesis->transactions);
    
    calculate_block_hash(genesis->previous_hash, "Genesis Block", genesis->timestamp, genesis->nonce,(unsigned char*)genesis->hash);
    
    return genesis;
}

// Proof of Work mining
void mine_block(Block* block) 
{
    printf("Mining block %d...\n", block->index);
    char target[block->difficulty + 1];
    memset(target, '0', block->difficulty);
    target[block->difficulty] = '\0';
    
    while (1) 
    {
        calculate_block_hash(block->previous_hash, 
                           block->transactions ? block->transactions->data : "No transactions",
                           block->timestamp, block->nonce, 
                           (unsigned char*)block->hash);

        if (strncmp(block->hash, target, block->difficulty) == 0) 
        {
            printf("Block mined! Nonce: %d, Hash: %s\n", block->nonce, block->hash);
            break;
        }
        
        block->nonce++;
    }
}

Block* create_new_block(Block* previous_block, Transaction* transactions) 
{
    Block* new_block = (Block*)malloc(sizeof(Block));
    new_block->index = previous_block->index + 1;
    new_block->timestamp = time(NULL);
    strcpy(new_block->previous_hash, previous_block->hash);
    new_block->transactions = transactions;
    new_block->merkle_root = build_merkle_tree(transactions);
    new_block->nonce = 0;
    new_block->difficulty = previous_block->difficulty;
    new_block->next = NULL;
    mine_block(new_block);
    return new_block;
}

// BLOCKCHAIN IMPLEMENTATION

typedef struct Blockchain 
{
    Block* head;
    Block* tail;
    int length;
} Blockchain;

Blockchain* create_blockchain() 
{
    Blockchain* blockchain = (Blockchain*)malloc(sizeof(Blockchain));
    blockchain->head = create_genesis_block();
    blockchain->tail = blockchain->head;
    blockchain->length = 1;
    return blockchain;
}

void add_block(Blockchain* blockchain, Transaction* transactions) 
{
    Block* new_block = create_new_block(blockchain->tail, transactions);
    blockchain->tail->next = new_block;
    blockchain->tail = new_block;
    blockchain->length++;
}

int verify_blockchain(const Blockchain* blockchain) 
{
    Block* current = blockchain->head;
    Block* previous = NULL;
    
    while (current) 
    {
        char calculated_hash[SHA256_BLOCK_SIZE * 2 + 1];
        calculate_block_hash(current->previous_hash,
                           current->transactions ? current->transactions->data : "No transactions",
                           current->timestamp, current->nonce,
                           (unsigned char*)calculated_hash);
        
        if (strcmp(calculated_hash, current->hash) != 0) 
        {
            printf("Block %d hash verification failed!\n", current->index);
            return 0;
        }
        
        if (previous && strcmp(current->previous_hash, previous->hash) != 0) 
        {
            printf("Block %d previous hash verification failed!\n", current->index);
            return 0;
        }
        
        previous = current;
        current = current->next;
    }
    
    printf("Blockchain verification successful!\n");
    return 1;
}

//SMART CONTRACTS 

typedef struct SmartContract 
{
    char address[64];
    char code[1024];
    int balance;
    struct SmartContract* next;
} SmartContract;

SmartContract* create_smart_contract(const char* address, const char* code) 
{
    SmartContract* contract = (SmartContract*)malloc(sizeof(SmartContract));
    strncpy(contract->address, address, sizeof(contract->address) - 1);
    strncpy(contract->code, code, sizeof(contract->code) - 1);
    contract->balance = 0;
    contract->next = NULL;
    return contract;
}

void execute_contract(SmartContract* contract, Transaction* tx) 
{
    printf("Executing contract %s with transaction: %s\n", 
           contract->address, tx->data);
    if (strstr(contract->code, "transfer") != NULL) 
    {
        printf("Transfer function executed\n");
    }
    
    if (strstr(contract->code, "mint") != NULL) 
    {
        printf("Mint function executed\n");
    }
}

//DEMONSTRATION

void print_blockchain(const Blockchain* blockchain) 
{
    printf("\n=== BLOCKCHAIN ===\n");
    Block* current = blockchain->head;
    
    while (current) 
    {
        printf("Block %d:\n", current->index);
        printf("  Timestamp: %ld\n", current->timestamp);
        printf("  Previous Hash: %s\n", current->previous_hash);
        printf("  Hash: %s\n", current->hash);
        printf("  Nonce: %d\n", current->nonce);
        printf("  Difficulty: %d\n", current->difficulty);
        
        Transaction* tx = current->transactions;
        printf("  Transactions:\n");
        while (tx) {
            printf("    - %s\n", tx->data);
            tx = tx->next;
        }
        
        printf("\n");
        current = current->next;
    }
}

void free_transactions(Transaction* transactions) 
{
    while (transactions) {
        Transaction* next = transactions->next;
        free(transactions);
        transactions = next;
    }
}

void free_blockchain(Blockchain* blockchain)
{
    Block* current = blockchain->head;
    while (current) 
    {
        Block* next = current->next;
        free_transactions(current->transactions);
        free(current);
        current = next;
    }
    free(blockchain);
}

int main() 
{
    printf("== Blockchain with Smart Contracts Implementation ==\n");
    
    Blockchain* blockchain = create_blockchain();
    
    Transaction* tx1 = create_transaction("Alice sends 10 BTC to Bob");
    Transaction* tx2 = create_transaction("Bob sends 5 BTC to Charlie");
    Transaction* tx3 = create_transaction("Charlie sends 3 BTC to Alice");
    
    tx1->next = tx2;
    tx2->next = tx3;
    
    add_block(blockchain, tx1);
 
    Transaction* tx4 = create_transaction("Dave sends 8 BTC to Eve");
    Transaction* tx5 = create_transaction("Eve sends 2 BTC to Frank");
    
    tx4->next = tx5;
    
    add_block(blockchain, tx4);
    
    print_blockchain(blockchain);
    
    verify_blockchain(blockchain);
    
    printf("\n== SMART CONTRACTS ==\n");
    SmartContract* contract1 = create_smart_contract(
        "0x742d35Cc6634C0532925a3b8D", 
        "function transfer(address to, uint amount) public returns (bool)"
    );
    
    SmartContract* contract2 = create_smart_contract(
        "0x842d35Cc6634C0532925a3b8E",
        "function mint(address to, uint amount) public returns (bool)"
    );
    
    Transaction* contract_tx = create_transaction("Call contract transfer function");
    execute_contract(contract1, contract_tx);
    execute_contract(contract2, contract_tx);
    
    free(contract_tx);
    free(contract1);
    free(contract2);
    free_blockchain(blockchain);
    
    return 0;
}
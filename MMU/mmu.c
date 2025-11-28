#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "list.h"
#include "util.h"

#define COALESCE_FLAG -99999

void TOUPPER(char * arr){
    for(int i=0; i<strlen(arr); i++){
        arr[i] = toupper(arr[i]);
    }
}

void get_input(char *args[], int input[][2], int *n, int *size, int *policy) 
{
    FILE *input_file = fopen(args[1], "r");
    if (!input_file) {
        fprintf(stderr, "Error: Invalid filepath\n");
        fflush(stdout);
        exit(0);
    }

    parse_file(input_file, input, n, size);
    fclose(input_file);
    
    TOUPPER(args[2]);
    
    if((strcmp(args[2],"-F") == 0) || (strcmp(args[2],"-FIFO") == 0))
        *policy = 1;
    else if((strcmp(args[2],"-B") == 0) || (strcmp(args[2],"-BESTFIT") == 0))
        *policy = 2;
    else if((strcmp(args[2],"-W") == 0) || (strcmp(args[2],"-WORSTFIT") == 0))
        *policy = 3;
    else {
        printf("usage: ./mmu <input file> -{F | B | W }  \n(F=FIFO | B=BESTFIT | W-WORSTFIT)\n");
        exit(1);
    }
}

void allocate_memory(list_t * freelist, list_t * alloclist, int pid, int blocksize, int policy) {
    int index = -1;
    
    if(policy == 1){
        index = list_get_index_of_by_Size(freelist, blocksize);
    }
    else if(policy == 2){
        node_t *current = freelist->head;
        int min_size = -1;
        int curr_index = 0;
        
        while(current != NULL){
            int curr_size = current->blk->end - current->blk->start + 1;
            if(curr_size >= blocksize){
                if(min_size == -1 || curr_size < min_size){
                    min_size = curr_size;
                    index = curr_index;
                }
            }
            current = current->next;
            curr_index++;
        }
    }
    else if(policy == 3){
        node_t *current = freelist->head;
        int max_size = 0;
        int curr_index = 0;
        
        while(current != NULL){
            int curr_size = current->blk->end - current->blk->start + 1;
            if(curr_size >= blocksize && curr_size > max_size){
                max_size = curr_size;
                index = curr_index;
            }
            current = current->next;
            curr_index++;
        }
        
        if(max_size == 0){
            index = -1;
        }
    }
    
    if(index == -1){
        printf("Error: Not Enough Memory\n");
        return;
    }
    
    block_t *blk = list_remove_at_index(freelist, index);
    if(blk == NULL){
        printf("Error: Not Enough Memory\n");
        return;
    }
    
    int original_end = blk->end;
    
    blk->pid = pid;
    blk->end = blk->start + blocksize - 1;
    
    list_add_ascending_by_address(alloclist, blk);
    
    if(original_end > blk->end){
        block_t *fragment = malloc(sizeof(block_t));
        if(fragment == NULL){
            return;
        }
        fragment->pid = 0;
        fragment->start = blk->end + 1;
        fragment->end = original_end;
        
        if(policy == 1){
            list_add_to_back(freelist, fragment);
        }
        else if(policy == 2){
            list_add_ascending_by_blocksize(freelist, fragment);
        }
        else if(policy == 3){
            list_add_descending_by_blocksize(freelist, fragment);
        }
    }
}

void deallocate_memory(list_t * alloclist, list_t * freelist, int pid, int policy) { 
    int index = list_get_index_of_by_Pid(alloclist, pid);
    
    if(index == -1){
        printf("Error: Can't locate Memory Used by PID: %d\n", pid);
        return;
    }
    
    block_t *blk = list_remove_at_index(alloclist, index);
    if(blk == NULL){
        printf("Error: Can't locate Memory Used by PID: %d\n", pid);
        return;
    }
    
    blk->pid = 0;
    
    if(policy == 1){
        list_add_to_back(freelist, blk);
    }
    else if(policy == 2){
        list_add_ascending_by_blocksize(freelist, blk);
    }
    else if(policy == 3){
        list_add_descending_by_blocksize(freelist, blk);
    }
}

list_t* coalese_memory(list_t * list){
    list_t *temp_list = list_alloc();
    if(temp_list == NULL){
        return list;
    }
    
    block_t *blk;
    
    while((blk = list_remove_from_front(list)) != NULL) {
        list_add_ascending_by_address(temp_list, blk);
    }
    
    list_coalese_nodes(temp_list);
    
    free(list);
    
    return temp_list;
}

void print_list(list_t * list, char * message){
    node_t *current = list->head;
    block_t *blk;
    int i = 0;
    
    printf("%s:\n", message);
    
    while(current != NULL){
        blk = current->blk;
        printf("Block %d:\t START: %d\t END: %d", i, blk->start, blk->end);
        
        if(blk->pid != 0)
            printf("\t PID: %d\n", blk->pid);
        else  
            printf("\n");
        
        current = current->next;
        i += 1;
    }
}

int main(int argc, char *argv[]) 
{
    int PARTITION_SIZE, inputdata[200][2], N = 0, Memory_Mgt_Policy;
    int i;
    list_t *FREE_LIST = list_alloc();
    list_t *ALLOC_LIST = list_alloc();
    
    if(argc != 3) {
        printf("usage: ./mmu <input file> -{F | B | W }  \n(F=FIFO | B=BESTFIT | W-WORSTFIT)\n");
        exit(1);
    }
    
    get_input(argv, inputdata, &N, &PARTITION_SIZE, &Memory_Mgt_Policy);
    
    block_t * partition = malloc(sizeof(block_t));
    if(partition == NULL){
        fprintf(stderr, "Error: Memory allocation failed\n");
        exit(1);
    }
    partition->start = 0;
    partition->end = PARTITION_SIZE + partition->start - 1;
    
    list_add_to_front(FREE_LIST, partition);
    
    for(i = 0; i < N; i++)
    {
        printf("************************\n");
        if(inputdata[i][0] != COALESCE_FLAG && inputdata[i][0] > 0) {
            printf("ALLOCATE: %d FROM PID: %d\n", inputdata[i][1], inputdata[i][0]);
            allocate_memory(FREE_LIST, ALLOC_LIST, inputdata[i][0], inputdata[i][1], Memory_Mgt_Policy);
        }
        else if (inputdata[i][0] != COALESCE_FLAG && inputdata[i][0] < 0) {
            printf("DEALLOCATE MEM: PID %d\n", abs(inputdata[i][0]));
            deallocate_memory(ALLOC_LIST, FREE_LIST, abs(inputdata[i][0]), Memory_Mgt_Policy);
        }
        else {
            printf("COALESCE/COMPACT\n");
            FREE_LIST = coalese_memory(FREE_LIST);
        }   
        
        printf("************************\n");
        print_list(FREE_LIST, "Free Memory");
        print_list(ALLOC_LIST,"\nAllocated Memory");
        printf("\n\n");
    }
    
    list_free(FREE_LIST);
    list_free(ALLOC_LIST);
    
    return 0;
}
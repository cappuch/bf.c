#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

#define INITIAL_TAPE_SIZE 30000

static int read_file(const char *path, char **buffer, size_t *length) {
  FILE *file;
  long size;
  size_t read_count;
  char *data;

  file = fopen(path, "rb");
  if (file == NULL) {
    return -1;
  }

  if (fseek(file, 0, SEEK_END) != 0) {
    fclose(file);
    return -1;
  }

  size = ftell(file);
  if (size < 0) {
    fclose(file);
    return -1;
  }

  if (fseek(file, 0, SEEK_SET) != 0) {
    fclose(file);
    return -1;
  }

  data = (char *)malloc((size_t)size + 1);
  if (data == NULL) {
    fclose(file);
    errno = ENOMEM;
    return -1;
  }

  read_count = fread(data, 1, (size_t)size, file);
  if (read_count != (size_t)size) {
    free(data);
    fclose(file);
    errno = EIO;
    return -1;
  }

  data[size] = '\0';
  fclose(file);

  *buffer = data;
  *length = (size_t)size;
  return 0;
}

static int build_jump_table(const char *program, size_t length, size_t **jumps) {
  size_t *table;
  size_t *stack;
  size_t stack_size;
  size_t i;

  table = (size_t *)malloc(length * sizeof(size_t));
  if (table == NULL) {
    return -1;
  }

  stack = (size_t *)malloc(length * sizeof(size_t));
  if (stack == NULL) {
    free(table);
    return -1;
  }

  stack_size = 0;
  for (i = 0; i < length; ++i) {
    if (program[i] == '[') {
      stack[stack_size++] = i;
    } else if (program[i] == ']') {
      if (stack_size == 0) {
        fprintf(stderr, "syntax error: unmatched ']' at position %zu\n", i);
        free(stack);
        free(table);
        return -1;
      }

      table[i] = stack[stack_size - 1];
      table[stack[stack_size - 1]] = i;
      stack_size--;
    }
  }

  if (stack_size != 0) {
    fprintf(stderr, "syntax error: unmatched '[' at position %zu\n",
            stack[stack_size - 1]);
    free(stack);
    free(table);
    return -1;
  }

  free(stack);
  *jumps = table;
  return 0;
}

static int run_program(const char *program, size_t length, const size_t *jumps) {
  unsigned char *tape;
  size_t tape_size;
  size_t pointer;
  size_t pc;

  tape = (unsigned char *)calloc(INITIAL_TAPE_SIZE, sizeof(unsigned char));
  if (tape == NULL) {
    return -1;
  }

  tape_size = INITIAL_TAPE_SIZE;
  pointer = 0;
  pc = 0;

  while (pc < length) {
    switch (program[pc]) {
      case '>':
        pointer++;
        if (pointer >= tape_size) {
          size_t new_size = tape_size * 2;
          unsigned char *new_tape;

          while (new_size <= pointer) {
            new_size *= 2;
          }

          new_tape = (unsigned char *)realloc(tape, new_size);
          if (new_tape == NULL) {
            free(tape);
            errno = ENOMEM;
            return -1;
          }

          for (; tape_size < new_size; ++tape_size) {
            new_tape[tape_size] = 0;
          }

          tape = new_tape;
          tape_size = new_size;
        }
        break;
      case '<':
        if (pointer == 0) {
          fprintf(stderr, "runtime error: data pointer moved below zero\n");
          free(tape);
          return -1;
        }
        pointer--;
        break;
      case '+':
        tape[pointer]++;
        break;
      case '-':
        tape[pointer]--;
        break;
      case '.':
        if (putchar((int)tape[pointer]) == EOF) {
          free(tape);
          return -1;
        }
        break;
      case ',':
      {
        int input = getchar();
        if (input == EOF) {
          tape[pointer] = 0;
        } else {
          tape[pointer] = (unsigned char)input;
        }
      }
      break;
      case '[':
        if (tape[pointer] == 0) {
          pc = jumps[pc];
        }
        break;
      case ']':
        if (tape[pointer] != 0) {
          pc = jumps[pc];
        }
        break;
      default:
        break;
    }
    pc++;
  }

  free(tape);
  return 0;
}

int main(int argc, char **argv) {
  char *program;
  size_t length;
  size_t *jumps;
  int status;

  if (argc != 2) {
    fprintf(stderr, "usage: %s <brainfuck-file>\n", argv[0]);
    return 1;
  }

  program = NULL;
  length = 0;
  jumps = NULL;

  if (read_file(argv[1], &program, &length) != 0) {
    perror("Failed to read file");
    return 1;
  }

  if (build_jump_table(program, length, &jumps) != 0) {
    free(program);
    return 1;
  }

  status = run_program(program, length, jumps);
  if (status != 0) {
    perror("Interpreter error");
  }

  free(jumps);
  free(program);
  return (status == 0) ? 0 : 1;
}

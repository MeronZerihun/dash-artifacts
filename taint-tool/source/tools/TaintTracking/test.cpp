#include <stdlib.h>
#include <unistd.h>
#include <syscall.h>
#include <stdio.h>
#include <fcntl.h>



int foo3(char *buf)
{
  if (buf[0] != 'A')
    return false;
  if (buf[1] != 'B')
    return false;
  if (buf[2] != 'C')
    return false;
  if (buf[3] != 'D')
    return false;
  return true;
}

int foo2(char a, char b, char c)
{
  a = 1;
  b = 2;
  c = 3;
  return 0;
}

int foo(char *buf)
{
  char c, b, a;

  c = buf[0];
  b = c;
  a = buf[8];
  foo2(a, b, c);
  return true;
}

int main(int ac, char **av)
{
  int fd;
  char *buf;

  buf = (char*)malloc(32);
  

  fd = open("./file.txt", O_RDONLY);
  read(fd, buf, 32), close(fd);
  foo3(buf);
}


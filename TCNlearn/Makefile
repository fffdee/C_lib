# Makefile for TCN Training
CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -std=c99
LDFLAGS = -lm

SRCS = tcn_train.c tcn.c activation.c loss.c gsd.c utils.c
OBJS = $(SRCS:.c=.o)
TARGET = tcn_train

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	del /Q $(TARGET).exe $(OBJS) 2>nul || rm -f $(TARGET) $(OBJS)

.PHONY: all clean

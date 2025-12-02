run:
	gcc -g -Wall -Wextra main.c sbuffer.c -o main.out -pthread
	./main.out

test:
	gcc -g -Wall -Wextra my_tests.c sbuffer.c -o test_sbuffer.out -pthread
	./test_sbuffer.out

clean:
	rm -f main.out test_sbuffer.out sensor_data_out.csv

zip:
	zip milestone3.zip *.c *.h Makefile

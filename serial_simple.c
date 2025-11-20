#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <errno.h>
#include <sys/select.h>

//per FERMARE il tutto premi crtl+a

int main(int argc, char *argv[]){
    const char *port = (argc > 1) ? argv[1] : "/dev/ttyACM0";       //porta e baud dell arduino uno
    const char *baud = (argc > 2) ? argv[2] : "9600";
    char cmd[64];

    snprintf(cmd, sizeof(cmd), "stty -F %s %s raw -echo", port, baud);

    if (system("stty raw -echo") != 0) {            //configuro la console (faccio fork piu robusta)
        fprintf(stderr, "Errore stty sulla console\n");
        return -1;
    }

    int fd = open(port, O_RDWR | O_NOCTTY);         // imposto flag per permessi
    if (fd < 0 ){
        system("stty sane"); //ripristino console
        return -1;
    }


    printf("OUTPUT ARDUINO :\n\n");
    fd_set fds;     //uso fcntl per gestione piu fine dei fd
    char c;
    int maxfd = (fd > STDIN_FILENO) ? fd : STDIN_FILENO;

    while (1) {
        FD_ZERO(&fds);
        FD_SET(fd, &fds);
        FD_SET(STDIN_FILENO, &fds);

        if (select(maxfd + 1, &fds, NULL, NULL, NULL) < 0) {
            perror("select");
            break;
        }
        if (FD_ISSET(fd, &fds)) {
            if (read(fd, &c, 1) == 1){
                write(STDOUT_FILENO, &c, 1);
            }
        }

        if (FD_ISSET(STDIN_FILENO, &fds)){
            if (read(STDIN_FILENO, &c, 1)== 1) {
                if ((unsigned char)c == 0x01) {
                    break;
                }
                write(fd, &c, 1);
            }
        }
    }

    close(fd);
    system("stty sane");        //ripristino stato console (rw)
    printf("BYE");
    return 0;
}
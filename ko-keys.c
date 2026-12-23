// SPDX-License-Identifier: MIT
/* 명시한 장치 하나, 한/영과 오른쪽 Alt만 8초간 검사. 입력 독점과 파일 기록은 없다. */
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

static long long ms(void)
{
	struct timespec t;
	if (clock_gettime(CLOCK_MONOTONIC,&t)) return -1;
	return (long long)t.tv_sec*1000+t.tv_nsec/1000000;
}

static void count(const struct input_event *e, unsigned n[2][3])
{
	if (e->type != EV_KEY || e->value<0 || e->value>2) return;
	if (e->code == KEY_HANGEUL) ++n[0][e->value];
	if (e->code == KEY_RIGHTALT) ++n[1][e->value];
}

int main(int argc, char **argv)
{
	unsigned n[2][3]={{0}};
	if (argc==2 && !strcmp(argv[1],"--test")) {
		struct input_event e={ .type=EV_KEY, .code=KEY_HANGEUL, .value=1 };
		count(&e,n); e.code=KEY_RIGHTALT; count(&e,n);
		e.code=KEY_A; count(&e,n); e.type=EV_MSC; e.code=KEY_HANGEUL; count(&e,n);
		return n[0][1]!=1 || n[1][1]!=1;
	}
	if (argc!=2 || strncmp(argv[1],"event",5) || !argv[1][5] ||
	    strspn(argv[1]+5,"0123456789")!=strlen(argv[1]+5) || strlen(argv[1])>12) {
		fputs("사용법: bash install.sh keys event번호\n",stderr);return 2;
	}
	char path[64];
	snprintf(path,sizeof(path),"/dev/input/%s",argv[1]);
	int fd=open(path,O_RDONLY|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);
	if(fd<0) {perror(path);return 1;}
	uint8_t bits[(KEY_CNT+7)/8]={0};
	bits[KEY_HANGEUL/8] |= 1u<<(KEY_HANGEUL%8);
	bits[KEY_RIGHTALT/8] |= 1u<<(KEY_RIGHTALT%8);
	struct input_mask mask={.type=EV_KEY,.codes_size=sizeof(bits),.codes_ptr=(uintptr_t)bits};
	if(ioctl(fd,EVIOCSMASK,&mask)<0){perror("EVIOCSMASK");close(fd);return 1;}
	puts("8초 안에 검사할 한/영 키 하나만 1회 눌렀다 놓으세요. 다른 입력을 하지 마세요.");
	fflush(stdout);
	struct pollfd p={.fd=fd,.events=POLLIN};
	long long end=ms()+8000;
	for (;;) {
		long long now=ms();
		if(now<0 || now>=end)break;
		int r=poll(&p,1,(int)(end-now));
		if(!r)break;
		if(r<0 && errno==EINTR)continue;
		if(r<0 || !(p.revents&POLLIN)){close(fd);return 1;}
		struct input_event ev[32];
		ssize_t bytes=read(fd,ev,sizeof(ev));
		if(bytes<0 && (errno==EAGAIN||errno==EINTR))continue;
		if(bytes<=0){close(fd);return 1;}
		for(size_t i=0;i<(size_t)bytes/sizeof(ev[0]);i++)count(&ev[i],n);
	}
	close(fd);
	for(int i=0;i<2;i++)printf("%s  누름 %u / 뗌 %u / 반복 %u\n",
		i?"KEY_RIGHTALT (100)":"KEY_HANGEUL (122)",n[i][1],n[i][0],n[i][2]);
	if(n[0][1] && n[1][1])puts("두 코드 감지. 한 번만 눌렀다면 KMSCON_KEEP_RALT=1을 검토하세요.");
	else if(n[0][1])puts("전용 한/영 키입니다. 오른쪽 Alt를 보존하려면 KMSCON_KEEP_RALT=1을 사용하세요.");
	else if(n[1][1])puts("오른쪽 Alt입니다. 기본 전환 또는 선택한 단독 탭 모드를 사용하세요.");
	else puts("두 키 모두 감지되지 않았습니다. 장치 선택과 Shift+Space 대체 키를 확인하세요.");
	return 0;
}

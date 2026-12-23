// SPDX-License-Identifier: MIT
/* 실제 kmscon 내부 경로를 호출한다. 테스트에서만 정적 함수와 PTY에 접근한다. */
#undef NDEBUG
#include <assert.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/wait.h>
#define pty_input fixture_pty_input
#include "misc/pty.c"
#undef pty_input
#undef LOG_SUBSYSTEM
#define kmscon_session_get_foreground fixture_foreground
#include "terminal.c"
#include "input/input_internal.h"
#include "shl/hook.h"

bool fixture_foreground(struct kmscon_session *unused) { return true; }

static struct input_dev dev;
static int slave;
static void press(unsigned code)
{
	uxkb_dev_process(&dev, 1, code);
	uxkb_dev_process(&dev, 0, code);
}

static long long now_ms(void)
{
	struct timespec ts;
	assert(clock_gettime(CLOCK_MONOTONIC, &ts) == 0);
	return ts.tv_sec * 1000LL + ts.tv_nsec / 1000000;
}

/* 한 번에 한 바이트씩 읽어 PTY의 분할 전송을 매번 검사한다. */
static void expect(const char *s)
{
	struct pollfd p = { .fd = slave, .events = POLLIN };
	long long limit = now_ms() + 1500;
	for (size_t i = 0; s[i];) {
		int left = (int)(limit - now_ms());
		assert(left > 0);
		int ready = poll(&p, 1, left);
		if (ready < 0 && errno == EINTR)
			continue;
		assert(ready > 0 && (p.revents & POLLIN));
		char ch;
		ssize_t n = read(slave, &ch, 1);
		if (n < 0 && (errno == EINTR || errno == EAGAIN))
			continue;
		assert(n == 1 && ch == s[i]);
		++i;
	}
	assert(poll(&p, 1, 0) == 0);
}

static void cancel_key(void)
{
	uxkb_dev_process(&dev, 1, KEY_LEFTCTRL);
	uxkb_dev_process(&dev, 1, KEY_LEFTSHIFT);
	press(KEY_SPACE);
	uxkb_dev_process(&dev, 0, KEY_LEFTSHIFT);
	uxkb_dev_process(&dev, 0, KEY_LEFTCTRL);
}

static uint32_t expected = 0xd55c;
static unsigned offset;
static int inspect(struct kmscon_text *txt, const struct tsm_screen_cell *cells,
		   struct kmscon_cursor *cursor)
{
	for (unsigned i = 0; i < txt->cols * txt->rows; ++i) {
		const struct tsm_screen_cell *c = kmscon_overlay(cursor, i % txt->cols, i / txt->cols);
		if (expected && i == offset)
			assert(c && c->ch == expected);
		else if (expected && i == offset + 1)
			assert(c && !c->ch);
		else
			assert(!c);
	}
	return 17;
}

/* 별도 PTY의 실제 제어 세션을 만든 뒤 소유 그룹이 바뀔 때
 * 이전 조합이 폐기되는지 확인한다. 호스트의 제어 터미널에는 접근하지 않는다. */
static void test_owner(struct kmscon_terminal *t)
{
	struct kmscon_pty *saved = t->pty;
	struct kmscon_pty other = {0};
	int ready[2], finish[2], status;
	char token;
	other.fd = posix_openpt(O_RDWR | O_NOCTTY);
	assert(other.fd >= 0 && !grantpt(other.fd) && !unlockpt(other.fd));
	int peer = open(ptsname(other.fd), O_RDWR | O_NOCTTY);
	assert(peer >= 0 && !pipe(ready) && !pipe(finish));
	t->pty = &other;
	assert(ko_sync(t));
	assert(ko_key(&t->ko, XKB_KEY_Hangul, 0));
	assert(ko_key(&t->ko, 'r', 0));
	assert(ko_preedit(&t->ko));
	pid_t child = fork();
	assert(child >= 0);
	if (!child) {
		close(ready[0]); close(finish[1]);
		if (setsid() < 0 || ioctl(peer, TIOCSCTTY, 0) < 0)
			_exit(2);
		if (write(ready[1], "!", 1) != 1)
			_exit(3);
		_exit(read(finish[0], &token, 1) == 1 ? 0 : 4);
	}
	close(ready[1]); close(finish[0]);
	assert(read(ready[0], &token, 1) == 1);
	assert(ko_sync(t) && t->ko_owner == child && !t->ko.active);
	assert(!ko_preedit(&t->ko));
	assert(write(finish[1], "!", 1) == 1);
	assert(waitpid(child, &status, 0) == child && WIFEXITED(status) && !WEXITSTATUS(status));
	close(ready[0]); close(finish[1]); close(peer); close(other.fd);
	t->pty = saved;
}

static void pump_echo(struct kmscon_terminal *t, size_t count)
{
	struct pollfd p = { .fd = t->pty->fd, .events = POLLIN };
	for (size_t i=0; i<count; i++) {
		char b;
		assert(poll(&p,1,1000)>0);
		assert(read(p.fd,&b,1)==1);
		pty_input(t->pty,&b,1,t);
	}
}

static void test_erase(struct kmscon_terminal *t)
{
	t->conf->backspace_delete = true;
	for (unsigned k=0;k<3;k++) {
		setenv("KMSCON_WIDE_ERASE",k?"1":"0",1);
		tsm_vte_hard_reset(t->vte);
		press(KEY_HANGEUL); press(KEY_G); press(KEY_K); press(KEY_S);
		press(KEY_R); press(KEY_M); press(KEY_F); press(KEY_HANGEUL);
		pump_echo(t,6);
		assert(tsm_screen_get_cursor_x(t->console)==4);
		if(k==2)press(KEY_CAPSLOCK);
		press(KEY_BACKSPACE);pump_echo(t,3);
		if(k==2)press(KEY_CAPSLOCK);
		const struct tsm_screen_cell *base=tsm_screen_draw2(t->console);
		assert(base[0].ch==0xd55c);
		if (k) {
			assert(base[2].ch!=0xae00 && tsm_screen_get_cursor_x(t->console)==2);
			press(KEY_A);pump_echo(t,1);press(KEY_BACKSPACE);pump_echo(t,3);
			assert(tsm_screen_get_cursor_x(t->console)==2);
		} else assert(tsm_screen_get_cursor_x(t->console)==3);
		press(KEY_ENTER); expect("한\n");pump_echo(t,1);
	}
	unsetenv("KMSCON_WIDE_ERASE");
}

/* 실제 프로그램의 화면 출력을 libtsm으로 돌려보낸다. */
static void drain_app(struct kmscon_terminal *t, int first_ms)
{
	struct pollfd p = { .fd=t->pty->fd, .events=POLLIN };
	char buf[4096];
	long long end=now_ms()+first_ms+1500;
	while (now_ms()<end && poll(&p,1,first_ms)>0) {
		ssize_t n=read(p.fd,buf,sizeof(buf));
		if (n<=0) break;
		pty_input(t->pty,buf,n,t);
		first_ms=75;
	}
}

static void ctrl(unsigned k)
{
	uxkb_dev_process(&dev,1,KEY_LEFTCTRL);press(k);uxkb_dev_process(&dev,0,KEY_LEFTCTRL);
}

static int app_test(struct kmscon_terminal *t, const char *app)
{
	if (!geteuid()) { fputs("Run apps as a normal user\n",stderr); return 2; }
	bool bash=!strcmp(app,"bash"), vim=!strcmp(app,"vim");
	if (!bash && !vim && strcmp(app,"nano")) return 2;
	const char *exe=bash?"/usr/bin/bash":vim?"/usr/bin/vim":"/usr/bin/nano";
	if (vim && access(exe,X_OK)!=0) exe="/usr/bin/vim.tiny";
	if (access(exe,X_OK)!=0) { printf("SKIP %s (missing)\n",app); return 77; }
	char dir[]="/tmp/kmscon-verify-XXXXXX";
	assert(mkdtemp(dir) && chdir(dir)==0);
	struct winsize size={.ws_row=24,.ws_col=80};
	assert(!ioctl(slave,TIOCSWINSZ,&size));
	assert(!tsm_screen_resize(t->console,80,24));
	t->conf->backspace_delete=true;
	tsm_vte_set_backspace_sends_delete(t->vte,true);
	pid_t child=fork();assert(child>=0);
	if (!child) {
		alarm(10);
		assert(setsid()>=0 && !ioctl(slave,TIOCSCTTY,0));
		for(int i=0;i<3;i++) assert(dup2(slave,i)==i);
		close(slave);close(t->pty->fd);
		clearenv();setenv("HOME",dir,1);setenv("PATH","/usr/bin:/bin",1);
		setenv("LC_ALL","C.UTF-8",1);setenv("TERM","xterm-256color",1);
		if (bash)
			execl(exe,"bash","--noprofile","--norc","-c",
			      "IFS= read -er -p 'KO> ' text && printf '%s\\n' \"$text\" > result", NULL);
		else if (vim)
			execl(exe,"vim","-Nu","NONE","-i","NONE","-n","-N","-c","set encoding=utf-8 backspace=2","result",NULL);
		else
			execl(exe,"nano","--ignorercfiles","result",NULL);
		_exit(127);
	}
	close(slave);drain_app(t,2000);
	if (vim) { press(KEY_I);drain_app(t,250); }
	/* 한글가 → 한글 → 한글 A. 조합 중 삭제와 확정 후 삭제 모두 검사한다. */
	press(KEY_HANGEUL);
	press(KEY_G);press(KEY_K);press(KEY_S);press(KEY_R);press(KEY_M);press(KEY_F);
	press(KEY_R);press(KEY_K);press(KEY_S);press(KEY_BACKSPACE);press(KEY_HANGEUL);
	drain_app(t,250);press(KEY_BACKSPACE);drain_app(t,250);
	press(KEY_SPACE);uxkb_dev_process(&dev,1,KEY_LEFTSHIFT);press(KEY_A);
	uxkb_dev_process(&dev,0,KEY_LEFTSHIFT);drain_app(t,250);
	if (bash) press(KEY_ENTER);
	else if (vim) {
		press(KEY_ESC);drain_app(t,250);
		uxkb_dev_process(&dev,1,KEY_LEFTSHIFT);press(KEY_Z);press(KEY_Z);
		uxkb_dev_process(&dev,0,KEY_LEFTSHIFT);
	} else {
		ctrl(KEY_O);drain_app(t,350);press(KEY_ENTER);drain_app(t,350);ctrl(KEY_X);
	}
	int status=0;pid_t done=0;
	for (int i=0;i<30 && !done;i++) {
		drain_app(t,50);done=waitpid(child,&status,WNOHANG);
		if(!done) usleep(30000);
	}
	if (!done) {kill(child,SIGKILL);waitpid(child,&status,0);}
	int fd=open("result",O_RDONLY|O_NOFOLLOW); char text[128];
	ssize_t n=fd<0?-1:read(fd,text,sizeof(text));
	if(fd>=0)close(fd);
	const char want[]="한글 A\n";
	bool ok=done==child && WIFEXITED(status) && WEXITSTATUS(status)==0 &&
		n==(ssize_t)(sizeof(want)-1) && !memcmp(text,want,n);
	printf("%s %s (exit=%d, bytes=%zd)\n",ok?"OK":"FAIL",app,status,n);
	if (!ok) {for(ssize_t i=0;i<n;i++) printf("%02x ",(unsigned char)text[i]);puts("");}
	unlink("result");unlink("result.save");unlink(".result.swp");
	if(chdir("/") || rmdir(dir)) fprintf(stderr,"Check test directory: %s\n",dir);
	return ok?0:1;
}

int main(int argc, char **argv)
{
	struct input in = { .repeat_delay = 300, .repeat_rate = 40 };
	struct conf_grab empty = {0};
	struct kmscon_conf_t cfg = {
		.grab_scroll_up=&empty, .grab_scroll_down=&empty, .grab_page_up=&empty,
		.grab_page_down=&empty, .grab_zoom_in=&empty, .grab_zoom_out=&empty,
		.grab_rotate_cw=&empty, .grab_rotate_ccw=&empty
	};
	struct kmscon_pty pt = {0};
	struct kmscon_terminal t = { .opened=true, .awake=true, .conf=&cfg, .pty=&pt };
	struct termios settings;
	unsetenv("KMSCON_CTRL_H");unsetenv("KMSCON_CTRL_C_ENGLISH");
	unsetenv("KMSCON_RALT_TAP");unsetenv("KMSCON_HIDDEN_CURSOR_PREEDIT");
	unsetenv("KMSCON_WIDE_ERASE");
	unsetenv("KMSCON_HIDE_RAW_PREEDIT");
	unsetenv("KMSCON_HIDE_PREEDIT");
	unsetenv("KMSCON_KEEP_ENTER");
	unsetenv("KMSCON_KEEP_RALT");
	unsetenv("KMSCON_STRICT_NOECHO");
	unsetenv("KMSCON_KEEP_SHIFT_SPACE");
	pt.fd = posix_openpt(O_RDWR | O_NOCTTY);
	assert(pt.fd >= 0 && !grantpt(pt.fd) && !unlockpt(pt.fd));
	slave = open(ptsname(pt.fd), O_RDWR | O_NOCTTY);
	assert(slave >= 0);
	assert(!tcgetattr(slave, &settings));
	if (argc==1 || !strcmp(argv[1],"syllables")) cfmakeraw(&settings);
	else enable_utf8_erase(&settings);
	assert(!tcsetattr(slave, TCSANOW, &settings));
	assert(!shl_ring_new(&pt.msgbuf));
	dlist_init(&t.screens);
	assert(!tsm_screen_new(&t.console, NULL, NULL));
	assert(!tsm_screen_resize(t.console, 8, 2));
	assert(!tsm_vte_new(&t.vte, t.console, write_event, &t, NULL, NULL));
	t.ko = (struct korean){ .hic=hangul_ic_new("2"), .send=ko_send, .data=&pt };
	assert(t.ko.hic);
	assert(!ev_eloop_new(&in.eloop));
	assert(!shl_hook_new(&in.key_hook));
	assert(!uxkb_layout_init(&in, "pc105", "us", NULL, NULL, NULL));
	dev.input = &in;
	assert(!uxkb_dev_init(&dev));
	assert(!input_register_key_cb(&in, input_event, &t));

	if(argc==2 && !strcmp(argv[1],"syllables")) {
	const int codes[]={KEY_A,KEY_B,KEY_C,KEY_D,KEY_E,KEY_F,KEY_G,KEY_H,KEY_I,KEY_J,KEY_K,KEY_L,KEY_M,KEY_N,KEY_O,KEY_P,KEY_Q,KEY_R,KEY_S,KEY_T,KEY_U,KEY_V,KEY_W,KEY_X,KEY_Y,KEY_Z};
	const char *cho="rRseEfaqQtTdwWczxvg";
	const char *jung[]={"k","o","i","O","j","p","u","P","h","hk","ho","hl","y","n","nj","np","nl","b","m","ml","l"};
	const char *jong[]={"","r","R","rt","s","sw","sg","e","f","fr","fa","fq","ft","fx","fv","fg","a","q","qt","t","T","d","w","c","z","x","v","g"};
	press(KEY_HANGEUL);
	int wrong=0;
	for(int i=0;i<11172;i++){
		char sequence[10], expected8[10]={0};
		snprintf(sequence,sizeof(sequence),"%c%s%s",cho[i/588],jung[i/28%21],jong[i%28]);
		for(char *p=sequence; *p;p++) {
			if (*p<'a') uxkb_dev_process(&dev,1,KEY_LEFTSHIFT);
			int key=codes[(*p|32)-'a'];
			uxkb_dev_process(&dev,1,key); uxkb_dev_process(&dev,0,key);
			if (*p<'a') uxkb_dev_process(&dev,0,KEY_LEFTSHIFT);
		}
		if(ko_preedit(&t.ko)!=0xac00+i) {
			if (wrong<5) printf("wrong %s %x expected %x\n",sequence,ko_preedit(&t.ko),0xac00+i);
			wrong++;
		}
		press(KEY_SPACE);
		size_t n=tsm_ucs4_to_utf8(0xac00+i,expected8); expected8[n]=' ';
		expect(expected8);
	}
	printf("11172 checks: preedit wrong %d\n",wrong);
	press(KEY_HANGEUL);
	return wrong!=0;
	}
	if(argc==2) return app_test(&t,argv[1]);
	/* 잠금 키는 조합을 확정하지 않는다. */
	press(KEY_HANGEUL); press(KEY_R); press(KEY_K);
	press(KEY_NUMLOCK); press(KEY_NUMLOCK);
	press(KEY_SCROLLLOCK); press(KEY_SCROLLLOCK);
	assert(ko_preedit(&t.ko)==0xac00); expect("");
	press(KEY_S); press(KEY_HANGEUL); expect("간");
	/* 리셋은 libtsm 파서에서 감지한다. 분할 수신과 단순 화면 지우기를 구분한다. */
	press(KEY_HANGEUL); press(KEY_R);
	pty_input(&pt, "\033[2J", 4, &t);
	assert(ko_preedit(&t.ko));
	pty_input(&pt, "\033", 1, &t);
	pty_input(&pt, "c", 1, &t);
	assert(!t.ko.active && !ko_preedit(&t.ko)); expect("");
	press(KEY_HANGEUL); press(KEY_R);
	pty_input(&pt, "\033[!p", 4, &t);
	assert(!t.ko.active); expect("");
	/* Alt를 누른 채 F와 단독 Alt를 구별한다. */
	setenv("KMSCON_RALT_TAP","1",1);
	press(KEY_RIGHTALT); assert(t.ko.active);
	press(KEY_RIGHTALT); assert(!t.ko.active); expect("");
	uxkb_dev_process(&dev,1,KEY_RIGHTALT); press(KEY_F);
	uxkb_dev_process(&dev,0,KEY_RIGHTALT);
	expect("\033f"); assert(!t.ko.active);
	press(KEY_RIGHTALT); assert(t.ko.active);
	uxkb_dev_process(&dev,1,KEY_RIGHTALT); press(KEY_F);
	uxkb_dev_process(&dev,0,KEY_RIGHTALT); expect("\033f");
	assert(t.ko.active); press(KEY_RIGHTALT); assert(!t.ko.active);
	uxkb_dev_process(&dev,1,KEY_RIGHTALT); press(KEY_HANGEUL);
	uxkb_dev_process(&dev,0,KEY_RIGHTALT); assert(t.ko.active); cancel_key();
	unsetenv("KMSCON_RALT_TAP");
	/* 입력 차단 중 Shift+Space는 버리지 않는다. */
	struct termios hidden=settings;
	hidden.c_lflag |= ICANON;
	assert(!tcsetattr(slave,TCSANOW,&hidden));
	press(KEY_A); uxkb_dev_process(&dev,1,KEY_LEFTSHIFT);
	press(KEY_SPACE); uxkb_dev_process(&dev,0,KEY_LEFTSHIFT);
	press(KEY_B); assert(!t.ko.active);
	uxkb_dev_process(&dev,1,KEY_LEFTCTRL); press(KEY_J);
	uxkb_dev_process(&dev,0,KEY_LEFTCTRL); expect("a b\n");
	assert(!tcsetattr(slave,TCSANOW,&settings));
	press(KEY_HANGEUL);press(KEY_R);press(KEY_K);
	uxkb_dev_process(&dev,1,KEY_LEFTCTRL);press(KEY_H);
	uxkb_dev_process(&dev,0,KEY_LEFTCTRL);expect("가\b");
	setenv("KMSCON_CTRL_H","1",1);
	setenv("KMSCON_CTRL_C_ENGLISH","1",1);
	press(KEY_R);press(KEY_K);
	uxkb_dev_process(&dev,1,KEY_LEFTCTRL);press(KEY_H);
	assert(ko_preedit(&t.ko)==0x3131);expect("");
	press(KEY_C);uxkb_dev_process(&dev,0,KEY_LEFTCTRL);
	expect("\003");assert(!t.ko.active);
	unsetenv("KMSCON_CTRL_H");unsetenv("KMSCON_CTRL_C_ENGLISH");
	setenv("KMSCON_KEEP_SHIFT_SPACE","1",1);
	uxkb_dev_process(&dev, 1, KEY_LEFTSHIFT); press(KEY_SPACE);
	uxkb_dev_process(&dev, 0, KEY_LEFTSHIFT); expect(" "); assert(!t.ko.active);
	unsetenv("KMSCON_KEEP_SHIFT_SPACE");
	press(KEY_A); expect("a");
	press(KEY_HANGEUL);
	uxkb_dev_process(&dev, 2, KEY_HANGEUL);
	assert(t.ko.active);
	press(KEY_G); assert(ko_preedit(&t.ko) == 0x314e);
	press(KEY_K); assert(ko_preedit(&t.ko) == 0xd558);
	press(KEY_S);
	assert(ko_preedit(&t.ko) == 0xd55c);
	expect("");
	/* 원본 글자와 다음 칸이 미리보기 후에도 그대로인지 확인한다. */
	struct kmscon_text_ops ops = { .draw=inspect };
	struct kmscon_text txt = { .ops=&ops, .cols=8, .rows=2 };
	tsm_vte_input(t.vte, "AB\r", 3);
	assert(kmscon_text_draw(&txt, t.console, true, true, ko_preedit(&t.ko)) == 17);
	const struct tsm_screen_cell *base = tsm_screen_draw2(t.console);
	assert(base[0].ch == 'A' && base[1].ch == 'B');
	tsm_screen_move_to(t.console, 7, 0); offset = 8;
	assert(kmscon_text_draw(&txt, t.console, false, true, 0xd55c) == 17);
	tsm_screen_move_to(t.console, 7, 1); offset = 14;
	assert(kmscon_text_draw(&txt, t.console, false, true, 0xd55c) == 17);
	press(KEY_R); expect("한");
	press(KEY_M); press(KEY_F); expect("");
	press(KEY_RIGHTALT); expect("글");
	assert(!t.ko.active);
	press(KEY_A); expect("a");
	uxkb_dev_process(&dev, 1, KEY_LEFTSHIFT);
	press(KEY_SPACE);
	press(KEY_R);
	uxkb_dev_process(&dev, 0, KEY_LEFTSHIFT);
	press(KEY_K); press(KEY_S); press(KEY_BACKSPACE); expect("");
	press(KEY_SPACE); expect("까 ");
	press(KEY_R); press(KEY_K); press(KEY_LEFT); expect("가\033[D");
	press(KEY_R); press(KEY_K);
	uxkb_dev_process(&dev, 1, KEY_LEFTCTRL);
	press(KEY_C);
	uxkb_dev_process(&dev, 0, KEY_LEFTCTRL);
	expect("\003");
	press(KEY_R); press(KEY_ESC); expect("ㄱ\033");
	assert(!t.ko.active);
	press(KEY_HANGEUL); press(KEY_R);
	settings.c_lflag |= ICANON;
	assert(!tcsetattr(slave, TCSANOW, &settings));
	press(KEY_HANGEUL);
	assert(!t.ko.active);
	assert(!ko_preedit(&t.ko));
	settings.c_lflag &= ~ICANON;
	assert(!tcsetattr(slave, TCSANOW, &settings));
	expect("");
	press(KEY_HANGEUL); press(KEY_R); press(KEY_K); press(KEY_ENTER);
	expect("가\r");
	ko_reset(&t.ko);
	press(KEY_F12); expect("\033[24~");
	setenv("KMSCON_STRICT_NOECHO", "1", 1);
	press(KEY_HANGEUL); assert(!t.ko.active);
	unsetenv("KMSCON_STRICT_NOECHO");
	press(KEY_HANGEUL); press(KEY_R); press(KEY_K); press(KEY_Q); press(KEY_T);
	press(KEY_SPACE); expect("값 ");
	press(KEY_R); press(KEY_K); press(KEY_S); press(KEY_K); press(KEY_SPACE);
	expect("가나 ");
	press(KEY_HANGEUL); assert(!t.ko.active);
	setenv("KMSCON_KEEP_RALT", "1", 1);
	press(KEY_RIGHTALT); assert(!t.ko.active); expect("");
	unsetenv("KMSCON_KEEP_RALT");
	/* 조합 취소, PTY에는 Esc 등 어떤 문자도 보내지 않아야 한다. */
	press(KEY_HANGEUL); press(KEY_R); press(KEY_K);
	cancel_key(); expect(""); assert(!t.ko.active && !ko_preedit(&t.ko));
	cancel_key(); expect("");
	press(KEY_HANGEUL); press(KEY_R); press(KEY_K); press(KEY_ENTER);
	expect("가\r"); assert(!t.ko.active);

	/* 분할된 진입 시퀀스와 한 번에 들어오는 화면 왕복. */
	press(KEY_HANGEUL); press(KEY_R);
	pty_input(&pt, "\033[?10", 5, &t);
	assert(ko_preedit(&t.ko));
	pty_input(&pt, "49h", 3, &t);
	assert(!t.ko.active && !ko_preedit(&t.ko));
	press(KEY_HANGEUL); press(KEY_R); press(KEY_K); press(KEY_ENTER);
	expect("가\r"); assert(t.ko.active);
	press(KEY_G);
	pty_input(&pt, "\033[?1049l", 8, &t);
	assert(!t.ko.active && !ko_preedit(&t.ko));
	press(KEY_HANGEUL); press(KEY_R);
	pty_input(&pt, "\033[?1049h\033[?1049l", 16, &t);
	assert(!t.ko.active && !ko_preedit(&t.ko)); expect("");

	/* 포그라운드 그룹 변경 모의, VT 비활성화, raw 미리보기 선택. */
	press(KEY_HANGEUL); press(KEY_R); t.ko_owner = -99;
	press(KEY_A); expect("a"); assert(!t.ko.active);
	press(KEY_HANGEUL); press(KEY_R); terminal_deactivate(&t);
	assert(!t.ko.active && !ko_preedit(&t.ko)); t.awake = true;
	setenv("KMSCON_HIDE_RAW_PREEDIT","1",1);
	press(KEY_HANGEUL); press(KEY_G);
	assert(ko_preedit(&t.ko) && !t.ko_preview);
	cancel_key(); unsetenv("KMSCON_HIDE_RAW_PREEDIT");
	setenv("KMSCON_HIDE_PREEDIT","1",1);
	press(KEY_HANGEUL); assert(!t.ko_preview); cancel_key();
	unsetenv("KMSCON_HIDE_PREEDIT");
	setenv("KMSCON_KEEP_ENTER","1",1);
	press(KEY_HANGEUL); press(KEY_ENTER); expect("\r"); assert(t.ko.active);
	cancel_key(); unsetenv("KMSCON_KEEP_ENTER");
	/* 실제 표준 줄 편집에서 확정된 마지막 글자의 3바이트가 전부 지워져야 한다. */
	tsm_vte_set_backspace_sends_delete(t.vte, true);
	settings.c_lflag |= ICANON | ECHO | ECHOE;
	settings.c_iflag |= ICRNL;
	settings.c_cc[VERASE] = 127;
	enable_utf8_erase(&settings);
	assert(!tcsetattr(slave, TCSANOW, &settings));
	test_erase(&t);
	press(KEY_HANGEUL); press(KEY_G); press(KEY_K); press(KEY_S);
	press(KEY_R); press(KEY_M); press(KEY_F); press(KEY_HANGEUL);
	press(KEY_BACKSPACE); press(KEY_ENTER); expect("한\n");
	press(KEY_HANGEUL); press(KEY_G); press(KEY_K); press(KEY_S);
	press(KEY_R); press(KEY_M); press(KEY_F);
	assert(ko_preedit(&t.ko)==0xae00);
	press(KEY_BACKSPACE); assert(ko_preedit(&t.ko)==0xadf8);
	press(KEY_BACKSPACE); assert(ko_preedit(&t.ko)==0x3131);
	press(KEY_BACKSPACE); assert(!ko_preedit(&t.ko));
	press(KEY_ENTER); expect("한\n");
	/* 커서 숨김, 스크롤백, 화면 크기 불일치. */
	expected = 0;
	tsm_screen_set_flags(t.console, TSM_SCREEN_HIDE_CURSOR);
	assert(kmscon_text_draw(&txt, t.console, false, true, 0xd55c) == 17);
	setenv("KMSCON_HIDDEN_CURSOR_PREEDIT","1",1);
	tsm_screen_move_to(t.console,0,0);offset=0;expected=0xd55c;
	assert(kmscon_text_draw(&txt,t.console,false,true,0xd55c)==17);
	expected=0;assert(kmscon_text_draw(&txt,t.console,false,true,0)==17);
	unsetenv("KMSCON_HIDDEN_CURSOR_PREEDIT");
	tsm_screen_reset_flags(t.console, TSM_SCREEN_HIDE_CURSOR);
	tsm_screen_set_max_sb(t.console, 10);
	tsm_vte_input(t.vte, "\r\n\r\n\r\n", 6);
	tsm_screen_sb_up(t.console, 1);
	assert(tsm_screen_sb_get_line_count(t.console) > tsm_screen_sb_get_line_pos(t.console));
	assert(kmscon_text_draw(&txt, t.console, true, true, 0xd55c) == 17);
	txt.cols = 7;
	assert(kmscon_text_draw(&txt, t.console, false, true, 0xd55c) == -EINVAL);
	test_owner(&t);
	uxkb_dev_destroy(&dev);
	free(dev.event.keysyms); free(dev.event.codepoints);
	free(dev.repeat_event.keysyms); free(dev.repeat_event.codepoints);
	uxkb_layout_destroy(&in);
	shl_hook_free(in.key_hook);
	ev_eloop_unref(in.eloop);
	hangul_ic_delete(t.ko.hic);
	tsm_vte_unref(t.vte);
	tsm_screen_unref(t.console);
	shl_ring_free(pt.msgbuf);
	close(pt.fd); close(slave);
	puts("OK: evdev/XKB -> kmscon input_event -> libhangul -> render + PTY");
	return 0;
}

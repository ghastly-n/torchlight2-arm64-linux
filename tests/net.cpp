#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/event.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <time.h>
static int kq; static int p[2];
static void*wr(void*){ usleep(200000); write(p[1],"x",1); return 0; }
#define T(n,c) printf("%-28s %s\n",n,(c)?"ok":"FAIL")
int main(){ setvbuf(stdout,0,_IONBF,0); kq=kqueue(); T("kqueue",kq>=0); pipe(p); fcntl(p[0],F_SETFL,O_NONBLOCK); struct kevent e[8],c; char b[64];
 T("pipe empty EAGAIN",read(p[0],b,1)<0&&errno==EAGAIN); EV_SET(&c,p[0],EVFILT_READ,EV_ADD,0,0,(void*)7); T("add pipe",kevent(kq,&c,1,0,0,0)==0);
 struct timespec z={0,100000000}; T("timeout",kevent(kq,0,0,e,8,&z)==0); pthread_t t; pthread_create(&t,0,wr,0); int n=kevent(kq,0,0,e,8,0); T("wake from thread",n==1&&e[0].ident==p[0]&&e[0].filter==EVFILT_READ&&e[0].data==1&&e[0].udata==(void*)7); T("level again",kevent(kq,0,0,e,8,&z)==1); read(p[0],b,9);
 int u=socket(AF_INET,SOCK_DGRAM,0),v=socket(AF_INET,SOCK_DGRAM,0); int one=1; T("nonblock ioctl",ioctl(u,FIONBIO,&one)==0); T("broadcast opt",setsockopt(u,SOL_SOCKET,SO_BROADCAST,&one,4)==0); int g=0; socklen_t gl=4; T("get opt",getsockopt(u,SOL_SOCKET,SO_BROADCAST,&g,&gl)==0&&g);
 sockaddr_in a={}; a.sin_len=sizeof a; a.sin_family=AF_INET; a.sin_addr.s_addr=htonl(INADDR_LOOPBACK); T("bind",bind(u,(sockaddr*)&a,sizeof a)==0); socklen_t l=sizeof a; getsockname(u,(sockaddr*)&a,&l); T("getsockname",a.sin_family==AF_INET&&a.sin_len==16&&a.sin_port);
 EV_SET(&e[0],u,EVFILT_READ,EV_ADD|EV_CLEAR,0,0,(void*)1); EV_SET(&e[1],u,EVFILT_WRITE,EV_ADD|EV_CLEAR,0,0,(void*)1); T("add udp",kevent(kq,e,2,0,0,0)==0); n=kevent(kq,0,0,e,8,&z); T("udp writable",n==1&&e[0].filter==EVFILT_WRITE); T("edge once",kevent(kq,0,0,e,8,&z)==0);
 iovec io={(void*)"hello",5}; msghdr m={}; m.msg_name=&a; m.msg_namelen=sizeof a; m.msg_iov=&io; m.msg_iovlen=1; T("sendmsg",sendmsg(v,&m,0)==5); n=kevent(kq,0,0,e,8,0); int rd=0; for(int i=0;i<n;i++) if(e[i].filter==EVFILT_READ) rd=1; T("udp readable",rd);
 sockaddr_in f={}; io.iov_base=b; io.iov_len=64; m.msg_name=&f; m.msg_namelen=sizeof f; T("recvmsg",recvmsg(u,&m,0)==5&&!memcmp(b,"hello",5)&&f.sin_family==AF_INET&&f.sin_addr.s_addr==htonl(INADDR_LOOPBACK)); T("empty again",recv(u,b,9,0)<0&&errno==EAGAIN);
 int s=socket(AF_INET,SOCK_STREAM,0),d=socket(AF_INET,SOCK_STREAM,0); a.sin_port=0; bind(s,(sockaddr*)&a,sizeof a); listen(s,5); l=sizeof a; getsockname(s,(sockaddr*)&a,&l); ioctl(d,FIONBIO,&one); int r=connect(d,(sockaddr*)&a,sizeof a); T("connect in progress",r==0||errno==EINPROGRESS); EV_SET(&c,d,EVFILT_WRITE,EV_ADD|EV_CLEAR,0,0,(void*)9); kevent(kq,&c,1,0,0,0); n=kevent(kq,0,0,e,8,&z); T("connected",n>=1&&e[0].udata==(void*)9); l=sizeof f; int h=accept(s,(sockaddr*)&f,&l); T("accept",h>=0&&f.sin_family==AF_INET); send(h,"abc",3,0); usleep(50000); T("recv",recv(d,b,9,0)==3); EV_SET(&c,d,EVFILT_READ,EV_ADD|EV_CLEAR,0,0,0); kevent(kq,&c,1,0,0,0); close(h); n=kevent(kq,0,0,e,8,&z); int eof=0; for(int i=0;i<n;i++) eof|=e[i].flags&EV_EOF; T("eof",eof);
 int x=socket(AF_INET,SOCK_STREAM,0); close(s); T("refused",connect(x,(sockaddr*)&a,sizeof a)<0&&errno==ECONNREFUSED); int s6=socket(AF_INET6,SOCK_DGRAM,0); sockaddr_in6 q={}; q.sin6_len=sizeof q; q.sin6_family=AF_INET6; T("ipv6 bind",s6>=0&&bind(s6,(sockaddr*)&q,sizeof q)==0); close(u); u=dup(p[0]); EV_SET(&c,u,EVFILT_READ,EV_ADD,0,0,(void*)5); T("reused number",kevent(kq,&c,1,0,0,0)==0); write(p[1],"y",1); n=kevent(kq,0,0,e,8,&z); T("reused event",n>=1); EV_SET(&c,u,EVFILT_READ,EV_DELETE,0,0,0); T("delete",kevent(kq,&c,1,0,0,0)==0); fd_set S; FD_ZERO(&S); FD_SET(p[0],&S); timeval tv={0,1000}; T("select",select(p[0]+1,&S,0,0,&tv)==1&&FD_ISSET(p[0],&S)); return 0; }

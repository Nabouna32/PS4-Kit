// SPDX-License-Identifier: MIT
#include <ps4-kit/mdns_transport.h>
#include <assert.h>

static struct in_addr address(uint32_t value)
{
    struct in_addr a;
    a.s_addr=htonl(value);
    return a;
}
int main(void)
{
    Ps4MdnsTransport io;
    ps4_mdns_transport_init(&io);
    assert(io.fd==-1);
    Ps4MdnsQuery q;
    memset(&q,0,sizeof(q));
    const uint8_t name[]={1,'x',5,'l','o','c','a','l',0};
    memcpy(q.name.bytes,name,sizeof(name));
    q.name.size=sizeof(name);
    q.id=1234;
    q.type=PS4_MDNS_A;
    q.deadline_ms=5001;
    struct in_addr local=address(UINT32_C(0xc0a80123)),mask=address(UINT32_C(0xffffff00));
    assert(ps4_mdns_transport_open(&io,local,mask,&q,0)==EINVAL && io.fd==-1);
    assert(ps4_mdns_transport_open(&io,local,address(0),&q,1)==EINVAL);
    io.address=local; io.netmask=mask;
    struct sockaddr_in peer;
    ps4_mdns_transport_sockaddr(&peer,address(UINT32_C(0xc0a80124)),5353);
    assert(ps4_mdns_transport_peer(&io,&peer));
    peer.sin_port=htons(5354); assert(!ps4_mdns_transport_peer(&io,&peer));
    peer.sin_port=htons(5353); peer.sin_addr=address(UINT32_C(0xc0a80224));
    assert(!ps4_mdns_transport_peer(&io,&peer));
    peer.sin_addr=address(UINT32_C(0xc0a801ff)); assert(!ps4_mdns_transport_peer(&io,&peer));
    peer.sin_addr=address(UINT32_C(0xc0a80100)); assert(!ps4_mdns_transport_peer(&io,&peer));
    uint8_t packet[PS4_MDNS_PACKET_MAX+1];
    Ps4MdnsRecord record;
    size_t count=123;
    Ps4MdnsStatus status=PS4_MDNS_OK;
    assert(ps4_mdns_transport_receive(&io,0,packet,&record,1,&count,&status)==EINVAL && !count);
    assert(ps4_mdns_transport_close(&io)==0);
    // Retain actual open/send code in the target linkage; never invoke LAN I/O.
    int (*volatile open_fn)(Ps4MdnsTransport *,struct in_addr,struct in_addr,
                             const Ps4MdnsQuery *,uint64_t)=ps4_mdns_transport_open;
    assert(open_fn!=NULL);
#ifndef __ORBIS__
    // Only a loopback socket, no multicast packet or fixed port.
    io.fd=socket(AF_INET,SOCK_DGRAM,0);
    assert(io.fd>=0);
    int flags=fcntl(io.fd,F_GETFL);
    assert(flags>=0 && fcntl(io.fd,F_SETFL,flags|O_NONBLOCK)==0);
    io.query=q;
    assert(ps4_mdns_transport_receive(&io,1,packet,&record,1,&count,&status)==EAGAIN);
    assert(status==PS4_MDNS_EMPTY && count==0);
    struct sockaddr_in local_loop;
    ps4_mdns_transport_sockaddr(&local_loop,address(UINT32_C(0x7f000001)),0);
    assert(bind(io.fd,(const struct sockaddr *)&local_loop,sizeof(local_loop))==0);
    socklen_t local_len=sizeof(local_loop);
    assert(getsockname(io.fd,(struct sockaddr *)&local_loop,&local_len)==0);
    int sender=socket(AF_INET,SOCK_DGRAM,0);
    assert(sender>=0);
    memset(packet,0,sizeof(packet));
    assert(sendto(sender,packet,12,0,(const struct sockaddr *)&local_loop,local_len)==12);
    assert(ps4_mdns_transport_receive(&io,1,packet,&record,1,&count,&status)==0);
    assert(status==PS4_MDNS_MISMATCH && count==0);
    assert(sendto(sender,packet,sizeof(packet),0,(const struct sockaddr *)&local_loop,local_len)==(ssize_t)sizeof(packet));
    assert(ps4_mdns_transport_receive(&io,1,packet,&record,1,&count,&status)==0);
    assert(status==PS4_MDNS_TRUNCATED && count==0);
    assert(close(sender)==0);

    assert(ps4_mdns_transport_receive(&io,5001,packet,&record,1,&count,&status)==0);
    assert(status==PS4_MDNS_EXPIRED && count==0);
    io.query.cancelled=1;
    assert(ps4_mdns_transport_receive(&io,1,packet,&record,1,&count,&status)==0);
    assert(status==PS4_MDNS_CANCELLED && count==0);
    assert(ps4_mdns_transport_close(&io)==0 && io.fd==-1);
    assert(ps4_mdns_transport_close(&io)==0);
#endif
    return 0;
}

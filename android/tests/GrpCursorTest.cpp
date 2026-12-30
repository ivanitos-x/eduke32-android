#include "../../source/build/include/android_grp_cursor.h"
#include <cassert>
#include <cstdio>
#include <random>
using namespace AndroidGrpCursor;
// Exercise the actual client against bounded mocked archive I/O.  Group 1
// is a nested archive in member 0 of group 0.
static constexpr int GRP_FILESYSTEM=255, BSEEK_SET=SEEK_SET;
static intptr_t groupfil[2]={10,0};
static uint8_t groupfilgrp[2]={GRP_FILESYSTEM,0};
static int32_t outerOffsets[]={16,116}, nestedOffsets[]={20,30};
static int32_t *gfileoffs[2]={outerOffsets,nestedOffsets};
static int32_t groupfilpos[2]={-1,-1};
static int32_t ioPosition=0, seeks=0, reads=0, lastCount=0;
static bool failSeek=false, failRead=false;
static int32_t Blseek(intptr_t fd,int32_t pos,int whence)
{
    assert(fd==10 && whence==SEEK_SET);
    ++seeks;
    if (failSeek) return -1;
    ioPosition=pos;return pos;
}
static int32_t Bread(intptr_t fd,void *buf,int32_t count)
{
    assert(fd==10 && buf && count>=0);
    ++reads;lastCount=count;
    if (failRead) return -1;
    ioPosition+=count;return count;
}
#include "../../source/build/include/android_grp_cursor_client.inc"

static void clientTests()
{
    int32_t cursor=8;char dst[16]{};
    assert(readGrpMember(1,0,cursor,dst,16)==2);
    assert(cursor==10 && groupfilpos[0]==46 && ioPosition==46 && lastCount==2);
    assert(readGrpMember(1,0,cursor,dst,16)==0 && seeks==1 && reads==1);
    assert(seekGrpMember(1,0,cursor,INT32_MAX,SEEK_SET)==INT32_MAX);
    assert(readGrpMember(1,0,cursor,dst,16)==0 && seeks==1 && reads==1);
    assert(seekGrpMember(1,0,cursor,1,SEEK_CUR)==-1 && cursor==INT32_MAX);
    assert(seekGrpMember(1,0,cursor,-11,SEEK_END)==-1 && cursor==INT32_MAX);
    assert(seekGrpMember(1,0,cursor,0,SEEK_SET)==0);
    failSeek=true;assert(readGrpMember(1,0,cursor,dst,16)==-1);
    assert(cursor==0 && groupfilpos[0]==-1 && reads==1);
    failSeek=false;failRead=true;assert(readGrpMember(1,0,cursor,dst,16)==-1);
    assert(cursor==0 && groupfilpos[0]==-1 && reads==2);
    failRead=false;assert(readGrpMember(1,0,cursor,dst,16)==10);
    assert(cursor==10 && groupfilpos[0]==46 && ioPosition==46 && reads==3);
}
int main()
{
    clientTests();
    int32_t physical=-99;
    assert(readWindow(0,30,40,10,100,physical)==0 && physical==-99);
    assert(readWindow(0,30,40,99,100,physical)==0 && physical==-99);
    assert(readWindow(0,30,40,-1,100,physical)==-1 && physical==-99);
    assert(readWindow(0,30,40,0,-1,physical)==-1 && physical==-99);
    assert(readWindow(INT32_MAX,1,2,0,1,physical)==-1 && physical==-99);
    assert(readWindow(INT32_MAX-1,0,2,0,2,physical)==-1 && physical==-99);
    assert(readWindow(100,30,40,8,100,physical)==2 && physical==138);
    assert(seekPosition(30,40,0,-1,SEEK_SET)==-1);
    assert(seekPosition(30,40,0,-11,SEEK_END)==-1);
    assert(seekPosition(30,40,5,INT32_MAX,SEEK_CUR)==-1);
    assert(seekPosition(30,40,0,10,SEEK_END)==20);
    assert(seekPosition(30,40,0,INT32_MAX,SEEK_SET)==INT32_MAX);
    assert(seekPosition(30,40,2,1,99)==-1);
    std::mt19937 gen(99313);
    unsigned cases=13;
    for (int i=0;i<100000;++i)
    {
        int32_t const begin=int32_t(gen()%100000), len=int32_t(gen()%10000);
        int32_t const end=begin+len, cursor=int32_t(gen()%20000)-5000;
        int32_t const request=int32_t(gen()%20000)-5000;
        int64_t const parent=i%2==0 ? int64_t(gen()%1000000) : int64_t(INT32_MAX)-(gen()%10000);
        int32_t expected=-1; int64_t abs=-1;
        if (cursor>=0 && request>=0)
        {
            if (cursor>=len || request==0) expected=0;
            else { expected=(request<len-cursor?request:len-cursor);abs=parent+begin+cursor;
                   if (abs+expected>INT32_MAX) expected=-1; }
        }
        physical=-99;
        assert(readWindow(parent,begin,end,cursor,request,physical)==expected);
        assert(expected>0 ? physical==abs : physical==-99);
        ++cases;
        for(int whence:{SEEK_SET,SEEK_CUR,SEEK_END})
        {
            int32_t const offset=int32_t(gen());
            int64_t const next=int64_t(offset)+(whence==SEEK_SET ? 0 : whence==SEEK_CUR?cursor:len);
            int32_t const want=next<0||next>INT32_MAX ? -1 : int32_t(next);
            assert(seekPosition(begin,end,cursor,offset,whence)==want);
            ++cases;
        }
    }
    std::printf("PASS %u GRP cursor/read-window checks and client I/O scenarios\n",cases);
}

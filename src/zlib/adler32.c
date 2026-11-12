/* adler32.c -- compute the Adler-32 checksum of a data stream (zlib 1.1.4) */

int adler32(unsigned int adler, unsigned char *buf, unsigned int len)
{
 unsigned int s1=adler&0xffffu,s2=adler>>16;int count;if(!buf)return 1;
while(len>0){count=(len<5552u)?(int)len:5552; len-=count; while(count>=16){s1 += buf[0]; s2 += s1;
s1 += buf[1]; s2 += s1;
s1 += buf[2]; s2 += s1;
s1 += buf[3]; s2 += s1;
s1 += buf[4]; s2 += s1;
s1 += buf[5]; s2 += s1;
s1 += buf[6]; s2 += s1;
s1 += buf[7]; s2 += s1;
s1 += buf[8]; s2 += s1;
s1 += buf[9]; s2 += s1;
s1 += buf[10]; s2 += s1;
s1 += buf[11]; s2 += s1;
s1 += buf[12]; s2 += s1;
s1 += buf[13]; s2 += s1;
s1 += buf[14]; s2 += s1;
s1 += buf[15]; s2 += s1;
 buf += 16; count-=16;} if(count!=0)do{s1+=*buf++;s2+=s1;}while(--count);s1%=65521u;s2%=65521u;}
return s1|(s2<<16);
}

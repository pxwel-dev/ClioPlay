/* Encode the simulator's RGB565 display log with the macOS ImageIO codecs.
 * Hold repeated frames for their original number of simulation ticks. */
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#import <CoreGraphics/CoreGraphics.h>
enum { N=480*272, SIZE=N*2 };
int main(int argc,const char**argv){
 @autoreleasepool{
  if(argc!=3)return 1;
  NSData*raw=[NSData dataWithContentsOfFile:@(argv[1]) options:NSDataReadingMappedIfSafe error:nil];
  if(!raw.length||raw.length%SIZE)return 2;
  NSUInteger n=raw.length/SIZE,frames=1;
  const uint16_t*px=raw.bytes;
  for(NSUInteger i=1;i<n;i++)frames+=memcmp(px+i*N,px+(i-1)*N,SIZE)!=0;
  NSURL*url=[NSURL fileURLWithPath:@(argv[2])];
  CGImageDestinationRef dest=CGImageDestinationCreateWithURL((__bridge CFURLRef)url,CFSTR("com.compuserve.gif"),frames,NULL);
  if(!dest)return 3;
  NSDictionary*props=@{(__bridge NSString*)kCGImagePropertyGIFDictionary:@{(__bridge NSString*)kCGImagePropertyGIFLoopCount:@0}};
  CGImageDestinationSetProperties(dest,(__bridge CFDictionaryRef)props);
  CGColorSpaceRef space=CGColorSpaceCreateDeviceRGB();
  for(NSUInteger start=0;start<n;){
   @autoreleasepool{
    NSUInteger end=start+1;
    const uint16_t*src=px+start*N;
    while(end<n&&!memcmp(src,px+end*N,SIZE))end++;
    NSMutableData*rgb=[NSMutableData dataWithLength:N*3];
    unsigned char*dst=rgb.mutableBytes;
    for(int i=0;i<N;i++){
     int v=src[i];
     *dst++=(v>>11)*255/31;*dst++=((v>>5)&63)*255/63;*dst++=(v&31)*255/31;
    }
    CGDataProviderRef provider=CGDataProviderCreateWithCFData((__bridge CFDataRef)rgb);
    CGImageRef image=CGImageCreate(480,272,8,24,480*3,space,(CGBitmapInfo)kCGImageAlphaNone,provider,NULL,false,kCGRenderingIntentDefault);
    NSDictionary*timing=@{(__bridge NSString*)kCGImagePropertyGIFDictionary:@{(__bridge NSString*)kCGImagePropertyGIFDelayTime:@(.04*(end-start))}};
    CGImageDestinationAddImage(dest,image,(__bridge CFDictionaryRef)timing);
    CGImageRelease(image);CGDataProviderRelease(provider);
    start=end;
   }
  }
  BOOL ok=CGImageDestinationFinalize(dest);CFRelease(dest);CGColorSpaceRelease(space);
  printf("%lu simulator ticks, %lu distinct frames\n",(unsigned long)n,(unsigned long)frames);
  return ok?0:4;
 }
}

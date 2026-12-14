#include <stdio.h>
#include "platform.h"
#include "xil_printf.h"


int main()
{
	int i = 1;
    init_platform();

    for(i = 1 ; i <= 10 ; i++)
    {
    	printf("%d.JH-ZYNQ7020\n\r",i);
    }
	print("Successfully ran 10 Times JH-ZYNQ7020\n\r");
    cleanup_platform();
    return 0;
}

#include <stdio.h>

int Test_Metadata(void);
int Test_Security(void);
int Test_Auth(void);
int Test_Image(void);

int main(void)
{
    if (Test_Metadata() != 0)
        return puts("metadata tests failed"), 1;
    if (Test_Security() != 0)
        return puts("security tests failed"), 1;
    if (Test_Auth() != 0)
        return puts("auth tests failed"), 1;
    if (Test_Image() != 0)
        return puts("image tests failed"), 1;
    puts("metadata, security, auth, and image tests passed");
    return 0;
}

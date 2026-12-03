#include <assert.h>
#include <stdio.h>
#include "gnss_fields.h"

int main(void)
{
    char empty[] = "+CGNSINF: 1,0,,,,,,,,,,,,,,,,,,,\r\nOK\r\n";
    char *fields[21];
    assert(gnss_split_fields(empty, fields, 21) == 21);
    assert(!strcmp(fields[0], "1") && !strcmp(fields[1], "0"));
    assert(!*fields[14] && !*fields[15] && !*fields[18]);
    char full[] = "+CGNSINF: 1,1,20261202223000.000,1.0,2.0,10,0,0,1,,1.2,1.5,0.9,,8,5,2,,35,3.0,4.0\r\n";
    assert(gnss_split_fields(full, fields, 21) == 21);
    assert(!strcmp(fields[10], "1.2"));
    assert(!strcmp(fields[14], "8") && !strcmp(fields[15], "5"));
    assert(!strcmp(fields[18], "35") && !strcmp(fields[20], "4.0"));
    char short_reply[] = "+CGNSINF: 1,0";
    assert(gnss_split_fields(short_reply, fields, 21) == 2);
    char invalid[] = "ERROR";
    assert(gnss_split_fields(invalid, fields, 21) == 0);
    puts("GNSS field parser tests passed");
}

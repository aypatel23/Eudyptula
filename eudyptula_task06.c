#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/uaccess.h>
#include <linux/string.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Ayushi Patel");
MODULE_DESCRIPTION("Task 06: Misc Character Device Driver");

/* Custom test ID string */
static const char eudyptula_id[] = "1234567890ab";

/*
 * SIMPLIFIED READ METHOD
 * Replaces manual *offp checks, size calculation, and copy_to_user()
 */
static ssize_t eudyptula_read(struct file *file, char __user *buf, size_t count, loff_t *offp)
{
    return simple_read_from_buffer(buf, count, offp, eudyptula_id, strlen(eudyptula_id));
}


/* 
 * SIMPLIFIED WRITE METHOD
 * Uses simple_write_to_buffer() to safely fetch data from user space,
 * then performs validation checks on the local kernel buffer.
 */
static ssize_t eudyptula_write(struct file *file, const char __user *buf, size_t count, loff_t *offp)
{
    char kbuf[64] = {0};
    ssize_t ret;

    /* Prevent overflow if written data exceeds kernel stack buffer */
    if (count >= sizeof(kbuf))
        return -EINVAL;

    /* Copy user data safely into kbuf and automatically update *offp */
    ret = simple_write_to_buffer(kbuf, sizeof(kbuf) - 1, offp, buf, count);
    if (ret < 0)
        return ret;

    /* Strip trailing newline character added by commands like 'echo' */
    if (ret > 0 && kbuf[ret - 1] == '\n')
        kbuf[ret - 1] = '\0';

    /* Validate input string against expected ID */
    if (strcmp(kbuf, eudyptula_id) == 0)
        return ret; /* Return bytes processed */

    return -EINVAL;
}


/* Connect system calls to driver callbacks */
static const struct file_operations eudyptula_fops = {
    .owner = THIS_MODULE,
    .read  = eudyptula_read,
    .write = eudyptula_write,
};

/* Register using the lightweight Misc Device framework */
static struct miscdevice eudyptula_misc_dev = {
    .minor = MISC_DYNAMIC_MINOR, /* Kernel automatically picks an unused minor number */
    .name  = "eudyptula",        /* Automatically creates /dev/eudyptula node */
    .fops  = &eudyptula_fops,
};

static int __init eudyptula_init(void)
{
    int ret;

    ret = misc_register(&eudyptula_misc_dev);
    if (ret) {
        pr_err("eudyptula: Failed to register misc device\n");
        return ret;
    }

    pr_info("eudyptula: Driver loaded and /dev/eudyptula created\n");
    return 0;
}

static void __exit eudyptula_exit(void)
{
    misc_deregister(&eudyptula_misc_dev);
    pr_info("eudyptula: Driver unloaded\n");
}

module_init(eudyptula_init);
module_exit(eudyptula_exit);

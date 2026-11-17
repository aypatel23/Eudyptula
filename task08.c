#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/string.h>
#include <linux/fs.h>
#include <linux/debugfs.h>
#include <linux/jiffies.h>
#include <linux/mutex.h>
#include <linux/slab.h>


MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("This is Task 8:Debugfs");
MODULE_AUTHOR("Ayushi Patel");


/* Part 1 : Custom test ID string */
static const char eudyptula_id[] = "1234567890ab";

/* Directory handle for /sys/kernel/debug/eudyptula */
static struct dentry *eudyptula_dir;

/* Part 3 */
/* Mutex to protect concurrent read/write access to foo_buf and foo_len */
static DEFINE_MUTEX(foo_lock);
/* Pointer to dynamically allocated PAGE_SIZE buffer and active data length */
static char *foo_buf;
static size_t foo_len;


/*
 * SIMPLIFIED READ METHOD
 * Replaces manual *offp checks, size calculation, and copy_to_user()
 */
static ssize_t id_read(struct file *file, char __user *buf, size_t count, loff_t *offp)
{
    return simple_read_from_buffer(buf, count, offp, eudyptula_id, strlen(eudyptula_id));
}

static ssize_t jiffies_read(struct file *file, char __user *buf, size_t count, loff_t *offp)
{
	char kbuf[32];
	int len;

	/* Format the current jiffies counter as an unsigned long string */
	len = snprintf(kbuf, sizeof(kbuf), "%lu\n", jiffies);

	return simple_read_from_buffer(buf, count, offp, kbuf, len);
}

static ssize_t foo_read(struct file *file, char __user *buf, size_t count, loff_t *offp)
{
	ssize_t ret;
	
	if (!foo_buf)
		return -ENOMEM;

	/* Acquire lock before reading shared buffer and length */
	if (mutex_lock_interruptible(&foo_lock))
		return -ERESTARTSYS;

	ret = simple_read_from_buffer(buf, count, offp, foo_buf, foo_len);

	mutex_unlock(&foo_lock);
	return ret;
}
/* 
 * SIMPLIFIED WRITE METHOD
 * Uses simple_write_to_buffer() to safely fetch data from user space,
 * then performs validation checks on the local kernel buffer.
 */
static ssize_t id_write(struct file *file, const char __user *buf, size_t count, loff_t *offp)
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

static ssize_t foo_write(struct file *file, const char __user *buf, size_t count, loff_t *offp)
{
	ssize_t ret;

	if (!foo_buf)
		return -ENOMEM;

	/* Reject writes larger than one page */
	if (*offp + count > PAGE_SIZE)
		return -EINVAL;

	/* Acquire lock before modifying shared buffer */
	if (mutex_lock_interruptible(&foo_lock))
		return -ERESTARTSYS;

	/* Clear old data when starting a fresh write at offset 0 */
	if (*offp == 0) {
		memset(foo_buf, 0, PAGE_SIZE);
		foo_len = 0;
	}

	ret = simple_write_to_buffer(foo_buf, PAGE_SIZE, offp, buf, count);
	if (ret > 0)
		foo_len = *offp;

	mutex_unlock(&foo_lock);
	return ret;
}


/* file operations table for the "id" file */
static const struct file_operations id_fops = {
    .owner = THIS_MODULE,
    .read  = id_read,
    .write = id_write,
};

/* file operations table for the "jiffies" file */
static const struct file_operations jiffies_fops = {
	.owner = THIS_MODULE,
	.read  = jiffies_read,
};

/* file operations table for the "foo" file */
static const struct file_operations foo_fops = {
	.owner = THIS_MODULE,
	.read  = foo_read,
	.write = foo_write,
};

/* Module Init and Exit */
static int __init task08_init(void)
{
	struct dentry *id_file;
	struct dentry *jiffies_file;
	struct dentry *foo_file;

	/* Allocate one zeroed page of kernel memory for 'foo' */
	foo_buf = kzalloc(PAGE_SIZE, GFP_KERNEL);
	if (!foo_buf)
		return -ENOMEM;

	/* Create /sys/kernel/debug/eudyptula/ */
	eudyptula_dir = debugfs_create_dir("eudyptula", NULL);
	if (IS_ERR(eudyptula_dir)) {
		pr_err("task08: Failed to create debugfs directory\n");
		return PTR_ERR(eudyptula_dir);
	}

	/*
	 * Create /sys/kernel/debug/eudyptula/{id, jiffies, foo}
	 * Mode 0666 makes it readable and writable by any user.
	 * Mode 0444 makes it read-only by any user.
	 * Mode 0644 makes it writable only by root but readable by anyone.
	 */

	id_file = debugfs_create_file("id", 0666, eudyptula_dir, NULL, &id_fops);
	if (IS_ERR(id_file)) {
		pr_err("task08: Failed to create 'id' debugfs file\n");
		debugfs_remove_recursive(eudyptula_dir);
		return PTR_ERR(id_file);
	}

	jiffies_file = debugfs_create_file("jiffies", 0444, eudyptula_dir, NULL, &jiffies_fops);
	if (IS_ERR(jiffies_file)) {
		pr_err("task08: Failed to create 'jiffies' debugfs file\n");
		debugfs_remove_recursive(eudyptula_dir);
		return PTR_ERR(jiffies_file);
	}


	foo_file = debugfs_create_file("foo", 0644, eudyptula_dir, NULL, &foo_fops);
	if (IS_ERR(foo_file)) {
		pr_err("task08: Failed to create 'foo' debugfs file\n");
		debugfs_remove_recursive(eudyptula_dir);
		return PTR_ERR(foo_file);
	}

	pr_info("task08: Debugfs entry /sys/kernel/debug/eduptula/{id,jiffies,foo} created\n");
	return 0;
}

static void __exit task08_exit(void)
{
	/* Recursively destroys 'eudyptula' and all files inside it */
	debugfs_remove_recursive(eudyptula_dir);
	kfree(foo_buf);
	pr_info("task08: Debugfs entry removed\n");
}

// Register the functions
module_init(task08_init);
module_exit(task08_exit);

// Information on debugfs functions from Documentation/filesystems/debugfs.rst
// Code using debugfs should include <linux/debugfs.h>.  Then, the first order
// of business will be to create at least one directory to hold a set of
// debugfs files::

//    struct dentry *debugfs_create_dir(const char *eudyptula, struct dentry *parent);

// This call, if successful, will make a directory called name underneath the
// indicated parent directory.

// The most general way to create a file within a debugfs directory is with::

//    struct dentry *debugfs_create_file(const char *id, umode_t mode,
//                                       struct dentry *parent, void *data,
//                                       const struct file_operations *fops);

/* Here, name is the name of the file to create, mode describes the access
permissions the file should have, parent indicates the directory which
should hold the file, data will be stored in the i_private field of the
resulting inode structure, and fops is a set of file operations which
implement the file's behavior. 
*/








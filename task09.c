#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/string.h>
#include <linux/fs.h>
#include <linux/kobject.h>
#include <linux/sysfs.h>
#include <linux/jiffies.h>
#include <linux/mutex.h>
#include <linux/slab.h>

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("This is Task 9:Sysfs");
MODULE_AUTHOR("Ayushi Patel");


/* Custom test ID string */
static const char eudyptula_id[] = "1234567890ab";

/* kobject representing /sys/kernel/eudyptula */
static struct kobject *eudyptula_kobj;

/* Mutex and dynamically allocated PAGE_SIZE buffer for 'foo' */
static DEFINE_MUTEX(foo_lock);
static char *foo_buf;
static size_t foo_len;


/*
 * SIMPLIFIED READ METHOD
 */

static ssize_t id_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%s\n", eudyptula_id);
}

static ssize_t jiffies_show(struct kobject *kobj, struct kobj_attribute *attr, char*buf)
{
	return sysfs_emit(buf, "%lu\n", jiffies);
}

	
static ssize_t foo_show(struct kobject *kobj, struct kobj_attribute *attr, char*buf)
{
	ssize_t ret;
	
	if (!foo_buf)
		return -ENOMEM;

	/* Acquire lock before reading shared buffer and length */
	if (mutex_lock_interruptible(&foo_lock))
		return -ERESTARTSYS;

	/* Copy up to foo_len bytes safely into the sysfs PAGE_SIZE buffer */
	memcpy(buf, foo_buf, foo_len);
	ret = foo_len;
	
	mutex_unlock(&foo_lock);
	return ret;
}

/* 
 * SIMPLIFIED WRITE METHOD
*/

/* id write */

static ssize_t id_store(struct kobject *kobj, struct kobj_attribute *attr,
                        const char *buf, size_t count)
{
    /* 'buf' is ALREADY in kernel space — you can read it directly! */
    if (sysfs_streq(buf, eudyptula_id))
        return count;

    return -EINVAL;
}

/* Jiffies doesn't require write */

/* foo write */

static ssize_t foo_store(struct kobject *kobj, struct kobj_attribute *attr,
                        const char *buf, size_t count)
{
	if (!foo_buf)
		return -ENOMEM;

	if(count > PAGE_SIZE)
		return -EINVAL;

	/* Acquire lock before modifying shared buffer */
	if (mutex_lock_interruptible(&foo_lock))
		return -ERESTARTSYS;

	memset(foo_buf, 0, PAGE_SIZE);
	memcpy(foo_buf, buf, count);
	foo_len = count;
	
	mutex_unlock(&foo_lock);
	return count;
}

/* Attribute format*/

static struct kobj_attribute id_attribute =
	__ATTR(id, 0644, id_show, id_store);

/* __ATTR_RO(name):
                 assumes default name_show and mode 0444
*/
static struct kobj_attribute jiffies_attribute =
        __ATTR_RO(jiffies);

static struct kobj_attribute foo_attribute =
	__ATTR(foo, 0644, foo_show, foo_store);

/* --- Attribute Group --- */
/*
static struct attribute *eudyptula_attrs[] = {
	&id_attribute.attr,
	&jiffies_attribute.attr,
	&foo_attribute.attr,
	NULL,
};

static struct attribute_group attr_group = {
	.attrs = eudyptula_attrs,
};
*/

/* Module Init and Exit */
static int __init task09_init(void)
{
	int ret;

	foo_buf = kzalloc(PAGE_SIZE, GFP_KERNEL);
	if (!foo_buf)
		return -ENOMEM;

	/* Create /sys/kernel/eudyptula/ */
	eudyptula_kobj = kobject_create_and_add("eudyptula", kernel_kobj);
	if (!eudyptula_kobj) {
		kfree(foo_buf);
		return -ENOMEM;
	}

	/*
	 * Create /sys/kernel/debug/eudyptula/{id, jiffies, foo}
	 * Mode 0644 makes it writable only by root but readable by anyone.
	 */
	/*
	   ret = sysfs_create_group(eudyptula_kobj, &attr_group);
	   if (ret) {
	   kobject_put(eudyptula_kobj);
	   kfree(foo_buf);
	   return ret;
	   }
	   */ 
	// Adding separate files
	ret = sysfs_create_file(eudyptula_kobj, &id_attribute.attr);
	if (ret)
		goto err_id;

	ret = sysfs_create_file(eudyptula_kobj, &jiffies_attribute.attr);
	if (ret)
		goto err_jiffies;

	ret = sysfs_create_file(eudyptula_kobj, &foo_attribute.attr);
	if (ret)
		goto err_foo;

	pr_info("task09: Sysfs entry /sys/kernel/debug/eduptula/{id,jiffies,foo} created\n");
	return 0;

err_foo:
	sysfs_remove_file(eudyptula_kobj, &id_attribute.attr);
err_jiffies:
	sysfs_remove_file(eudyptula_kobj, &id_attribute.attr);
err_id:
	kobject_put(eudyptula_kobj);
	kfree(foo_buf);
	return ret;
}

static void __exit task09_exit(void)
{
	/*
	 * kobject_put() decrements refcount to 0, automatically removes
	 * all sysfs attribute files and the directory, and frees the kobject.
	 */

	sysfs_remove_file(eudyptula_kobj, &foo_attribute.attr);
	sysfs_remove_file(eudyptula_kobj, &jiffies_attribute.attr);
	sysfs_remove_file(eudyptula_kobj, &id_attribute.attr);

	kobject_put(eudyptula_kobj);
	kfree(foo_buf);
	pr_info("task09: Sysfs entries removed and memory freed\n");
}

// Register the functions
module_init(task09_init);
module_exit(task09_exit);

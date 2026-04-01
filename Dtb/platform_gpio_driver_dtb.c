#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/version.h>
#include <linux/init.h>
#include <linux/platform_device.h>
#include <linux/gpio.h>
#include <linux/fs.h>
#include <linux/errno.h>
#include <linux/uaccess.h>
#include <linux/version.h>
#include <linux/types.h>
#include <linux/kdev_t.h>
#include <linux/device.h>
#include <linux/cdev.h>
#include <linux/of.h>
 
#define DRIVER_NAME "Sample_Pldrv"
static unsigned int gpio_number = 0;
 
static dev_t first;         // Global variable for the first device number
static struct cdev c_dev;     // Global variable for the character device structure
static struct class *cl;     // Global variable for the device class

static int init_result;
static struct gpio_desc *my_gpiod;

static ssize_t gpio_read( struct file* F, char *buf, size_t count, loff_t *f_pos )
{
	unsigned char temp = gpio_get_value(gpio_number);
	//temp = gpiod_get_value(my_gpiod);

	if( copy_to_user( buf, &temp, 1 ) )
	{
		return -EFAULT;
	}
	return count;
}

static ssize_t gpio_write( struct file* F, const char *buf, size_t count, loff_t *f_pos )
{
	char temp;

	if (copy_from_user(&temp, buf, count))
	{
		return -EFAULT;
	}

	printk(KERN_INFO "Executing WRITE.\n");

	switch(temp)
	{
		case '0':
			gpio_set_value(gpio_number, 0);
			//gpiod_set_value(my_gpiod, 0);
			break;

		case '1':
			gpio_set_value(gpio_number, 1);
			//gpiod_set_value(my_gpiod, 1);
			break;

		default:
			printk("Wrong option.\n");
			break;
	}

	return count;
}

static int gpio_open( struct inode *inode, struct file *file )
{
	return 0;
}

static int gpio_close( struct inode *inode, struct file *file )
{
	return 0;
}

static struct file_operations FileOps =
{
	.owner        = THIS_MODULE,
	.open         = gpio_open,
	.read         = gpio_read,
	.write        = gpio_write,
	.release      = gpio_close,
};

static int sample_drv_probe(struct platform_device *pdev) {
	struct device_node *np = pdev->dev.of_node;
	int ret;
	struct device *dev_ret;
	printk("Probe Called\n");

	//TODO: Get the property "led-number" into gpio_number
	of_property_read_u32(np, "led-number", &gpio_number);
	/* 
	 * gpio_request_one is must when directly operating on pin numbers
	 * Not required when using devm_gpiod_get 
	 */
    if ((ret = gpio_request_one(gpio_number, GPIOF_OUT_INIT_LOW, "led1")) != 0) {
        printk("GPIO request failed %d\n", ret);
        return ret;
    }
#if 0
	/*
	 * Using the descriptor based gpio
	 * In dtb, its led1-gpios
	 */
	my_gpiod = devm_gpiod_get(&pdev->dev, "led1", GPIOD_OUT_LOW);
	if (IS_ERR(my_gpiod)) {
		printk("Getting descriptor failed\n");
		return -1;
	}
	printk("Led Number from gpios is %d\n", desc_to_gpio(my_gpiod));
#endif
	printk("Led Number is %d\n", gpio_number);
#if (LINUX_VERSION_CODE < KERNEL_VERSION(6,11,0))
	my_gpiod = gpio_to_desc(53);
#else
	my_gpiod = gpio_to_desc(533);
#endif
	if (IS_ERR(my_gpiod)) {
		printk("Getting descriptor failed for Gpio Number \n");
		return -1;
	}

	printk("Led Number from gpio to desc is %d\n", desc_to_gpio(my_gpiod));

	//gpio_number = *(unsigned int *)(pdev->dev.platform_data);
	init_result = alloc_chrdev_region(&first, 0, 1, "gpio_drv");

	if (0 > init_result)
	{
		printk(KERN_ALERT "Device Registration failed\n");
		return -1;
	}
	printk("Major Nr: %d\n", MAJOR(first));

#if (LINUX_VERSION_CODE < KERNEL_VERSION(6,4,0))
	if (IS_ERR(cl = class_create(THIS_MODULE, "gpiodrv")))
#else
	if (IS_ERR(cl = class_create("gpiodrv")))
#endif
	{
		printk(KERN_ALERT "Class creation failed\n");
		unregister_chrdev_region(first, 1);
		return PTR_ERR(cl);
	}

	if((dev_ret = device_create( cl, NULL, first, NULL, "gpio_drv%d", 0)) == NULL )
	{
		printk(KERN_ALERT "Device creation failed\n");
		class_destroy(cl);
		unregister_chrdev_region(first, 1);
		return PTR_ERR(dev_ret);
	}

	cdev_init(&c_dev, &FileOps);

	if (cdev_add(&c_dev, first, 1) == -1)
	{
		printk( KERN_ALERT "Device addition failed\n" );
		device_destroy( cl, first );
		class_destroy( cl );
		unregister_chrdev_region( first, 1 );
		return -1;
	}

	return 0;
}

#if (LINUX_VERSION_CODE < KERNEL_VERSION(6,11,0))
static int sample_drv_remove(struct platform_device *pdev) 
#else
static void sample_drv_remove(struct platform_device *pdev) 
#endif
{
	cdev_del(&c_dev);
	device_destroy(cl, first);
	class_destroy(cl);
	unregister_chrdev_region(first, 1);
	gpio_free(gpio_number);

	printk(KERN_ALERT "Device unregistered\n");

#if (LINUX_VERSION_CODE < KERNEL_VERSION(6,11,0))
	return 0;
#endif
}

//TODO: Add the compatible string and assign it "my-led"
static const struct of_device_id gpio_led_dt[] = {
	    { .compatible = "my-led"},
		{ }
};  
MODULE_DEVICE_TABLE(of, gpio_led_dt);

static struct platform_driver sample_pldriver = {
	.probe          = sample_drv_probe,
	.remove         = sample_drv_remove,
	.driver = {
		.name  = DRIVER_NAME,
		//TODO: Add the of_match_table
		.of_match_table = of_match_ptr(gpio_led_dt),
	},
};

static int init_gpio(void)
{
	printk(KERN_ALERT "\n Welcome to sample Platform driver.... \n");

	/* Registering with Kernel */
	platform_driver_register(&sample_pldriver);

	return 0;
}

void cleanup_gpio(void)
{
	printk(KERN_ALERT "\n Thanks....Exiting sample Platform driver... \n");

	/* Unregistering from Kernel */
	platform_driver_unregister(&sample_pldriver);

	return;
}

module_init(init_gpio);
module_exit(cleanup_gpio);

MODULE_AUTHOR("Embitude Information Technologies <info@embitude.in>");
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("BeagleBone Black GPIO Driver");

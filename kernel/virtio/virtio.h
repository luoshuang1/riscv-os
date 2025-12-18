/*
 * VirtIO设备定义
 * 
 * 用于mmio接口和virtio描述符。
 * 仅在qemu上测试过。
 * 这是"传统"virtio接口。
 *
 * virtio规范:
 * https://docs.oasis-open.org/virtio/virtio/v1.1/virtio-v1.1.pdf
 */

// virtio mmio控制寄存器，从0x10001000开始映射
// 来自qemu virtio_mmio.h
#define VIRTIO_MMIO_MAGIC_VALUE		0x000 // 0x74726976
#define VIRTIO_MMIO_VERSION		0x004 // 版本；1是传统版本
#define VIRTIO_MMIO_DEVICE_ID		0x008 // 设备类型；1是网络，2是磁盘
#define VIRTIO_MMIO_VENDOR_ID		0x00c // 0x554d4551
#define VIRTIO_MMIO_DEVICE_FEATURES	0x010
#define VIRTIO_MMIO_DRIVER_FEATURES	0x020
#define VIRTIO_MMIO_GUEST_PAGE_SIZE	0x028 // PFN的页面大小，只写
#define VIRTIO_MMIO_QUEUE_SEL		0x030 // 选择队列，只写
#define VIRTIO_MMIO_QUEUE_NUM_MAX	0x034 // 当前队列最大大小，只读
#define VIRTIO_MMIO_QUEUE_NUM		0x038 // 当前队列大小，只写
#define VIRTIO_MMIO_QUEUE_ALIGN		0x03c // used ring对齐，只写
#define VIRTIO_MMIO_QUEUE_PFN		0x040 // 队列的物理页号，读/写
#define VIRTIO_MMIO_QUEUE_READY		0x044 // 就绪位
#define VIRTIO_MMIO_QUEUE_NOTIFY	0x050 // 只写
#define VIRTIO_MMIO_INTERRUPT_STATUS	0x060 // 只读
#define VIRTIO_MMIO_INTERRUPT_ACK	0x064 // 只写
#define VIRTIO_MMIO_STATUS		0x070 // 读/写

// 状态寄存器位，来自qemu virtio_config.h
#define VIRTIO_CONFIG_S_ACKNOWLEDGE	1
#define VIRTIO_CONFIG_S_DRIVER		2
#define VIRTIO_CONFIG_S_DRIVER_OK	4
#define VIRTIO_CONFIG_S_FEATURES_OK	8

// 设备特性位
#define VIRTIO_BLK_F_RO              5	// 磁盘是只读的
#define VIRTIO_BLK_F_SCSI            7	// 支持scsi命令透传
#define VIRTIO_BLK_F_CONFIG_WCE     11	// 配置中可用写回模式
#define VIRTIO_BLK_F_MQ             12	// 支持多于一个vq
#define VIRTIO_F_ANY_LAYOUT         27
#define VIRTIO_RING_F_INDIRECT_DESC 28
#define VIRTIO_RING_F_EVENT_IDX     29

// virtio描述符数量
// 必须是2的幂
#define NUM 8

struct VRingDesc {
  uint64 addr;
  uint32 len;
  uint16 flags;
  uint16 next;
};
#define VRING_DESC_F_NEXT  1 // 与另一个描述符链接
#define VRING_DESC_F_WRITE 2 // 设备写入（vs 读取）

struct VRingUsedElem {
  uint32 id;   // 完成的描述符链起始索引
  uint32 len;
};

// 磁盘操作
#define VIRTIO_BLK_T_IN  0 // 读磁盘
#define VIRTIO_BLK_T_OUT 1 // 写磁盘

struct UsedArea {
  uint16 flags;
  uint16 id;
  struct VRingUsedElem elems[NUM];
};

